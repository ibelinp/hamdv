/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
/* Joins the receiver in rx/src (locking, timing, tuning: David Rowe and others, BSD 2-Clause, with our notch and wide tuning) to our decoder (voice.c).
 * What the decoder gets is computed here, the same as in training. */
#include "rx2.h"
#include "voice.h"
#include "text.h"
#include "rade_rx_v2.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NC   RADE_V2_NC
#define M    RADE_V2_M
#define CP   RADE_V2_NCP
#define SYM  RADE_V2_SYM_LEN
#define NVAL (VO_NIN / 2)
#define PI   3.14159265358979323846
#define NEAR 4               /* samples either side of the timing */
#ifndef QUIET
#define QUIET .12f           /* nothing there: noise alone gives .06, seldom over .11 */
#define CLEAR .16f           /* from here on the voice is left as it is: a signal of -10 dB gives .22, seldom under .17 */
#endif
#define WEAK .32f             /* prefix correlation of a station of about -8 dB */

struct rx2 {
    rade_rx_v2_state r; voice *v;
    RADE_COMP bank[NC + 2][M];                                /* carriers and an empty place on either side */
    double ph; int n; float avg, sg, se; float loud1[NC]; RADE_COMP sc;        /* phase of the tuning; symbols so far; running averages */
    float z[2][NVAL]; int have, since, playing; long fed, start;
    text t; float bit;
    RADE_COMP near[2 * NEAR + 1]; float at, want, loud, peak;             /* prefix correlation around the timing, over half a second; loudness of the voice, 0 to 1 */
};

/* RADE's own network that tells the first symbol of a frame from the second */
float rade_frame_sync(const RADESync *s, const float *x, int arch) {
    float h[64], g[64], o; const float *w = s->w; (void)arch;
    memcpy(h, w + 56 * 64, sizeof h);
    for (int j = 0; j < 56; j++, w += 64) for (int i = 0; i < 64; i++) h[i] += x[j] * w[i];
    w += 64; memcpy(g, w + 64 * 64, sizeof g);
    for (int j = 0; j < 64; j++, w += 64) if (h[j] > 0) for (int i = 0; i < 64; i++) g[i] += h[j] * w[i];
    w += 64; o = w[64];
    for (int j = 0; j < 64; j++) if (g[j] > 0) o += g[j] * w[j];
    return 1.0f / (1.0f + expf(-o));
}

rx2 *rx2_open(const char *weights) {
    rx2 *r = calloc(1, sizeof *r); if (!r) return NULL;
    if (!(r->v = voice_open(weights)) || rade_rx_v2_init(&r->r, 1)) { rx2_close(r); return NULL; }
    r->r.sync_model.w = voice_sync_weights(r->v); text_init(&r->t, voice_text_weights(r->v));
    for (int c = 0; c < NC + 2; c++) for (int n = 0; n < M; n++) { double a = -2 * PI * (1000.0 + 62.5 * c) * n / RADE_FS; r->bank[c][n].real = (float)cos(a); r->bank[c][n].imag = (float)sin(a); }
    return r;
}
void  rx2_close(rx2 *r) { if (r) { voice_close(r->v); free(r); } }
int   rx2_nin(const rx2 *r) { return rade_rx_v2_nin(&r->r); }
int   rx2_sync(const rx2 *r) { return r->r.state == RADE_RX_V2_SYNC; }
float rx2_snr(const rx2 *r) { return r->r.snr_est_dB; }
float rx2_tuning(const rx2 *r) { return rade_rx_v2_freq_offset(&r->r); }
float rx2_text(const rx2 *r) { return r->bit; }
long  rx2_start(const rx2 *r) { return r->start; }

/* How much signal there is right now. The receiver holds on through short gaps, and without a signal the network would make sounds of its own: those are turned down. */
static float present(rx2 *r) {
    int g = (int)lrintf(r->r.delta_hat), hop = fabsf(r->r.delta_hat - r->at) > NEAR; float top = 0; r->at = r->r.delta_hat;
    for (int i = -NEAR; i <= NEAR; i++) {
        int k = (g + i + SYM) % SYM; RADE_COMP *a = &r->near[i + NEAR], n = r->r.Ry_norm[k];
        if (hop || !r->playing) *a = r->r.Ry_smooth[k]; else { a->real += .04f * (n.real - a->real); a->imag += .04f * (n.imag - a->imag); }
        float m = rade_cabs(*a); if (m > top) top = m;
    }
    /* A station that has been weak for some seconds: go by the slower measure of the receiver, which sees more. Not for a strong one that just stopped. */
    r->peak = !r->playing || top > r->peak * .997f ? top : r->peak * .997f;
    float a = (top - QUIET) / (CLEAR - QUIET), b = r->peak < WEAK ? (r->r.both - .16f) / .1f : 0; if (b > a) a = b;
    return a <= 0 ? 0 : a >= 1 ? 1 : a;
}

#ifndef TOWER
#define TOWER   8.0f          /* so many times the power of the middle one */
#endif
#ifndef TOWER_FAR
#define TOWER_FAR 40.0f       /* without a neighbor at the edge: a deep fade gives 10 and more */
#endif
#ifndef TOWER_A
#define TOWER_A 0.2f
#endif
static float lg(float a, float b) { return log10f((a + 1e-12f) / (b + 1e-12f)); }

/* The symbol the receiver just took, to the decoder's numbers: 14 carriers in two windows, one early and one late in the prefix, and five measures of quality */
static void symbol(rx2 *r, float *z) {
    static const int win[2] = {2, 30};
    const RADE_COMP *raw = r->r.raw_buf + RADE_V2_RAW_SIZE - r->r.sym_back, *b = r->r.rx_buf + RADE_V2_RX_BUF_SIZE + (RADE_BPF_NTAP - 1) / 2 - r->r.sym_back;
    const double w = 2 * PI * rx2_tuning(r) / RADE_FS; float p = 0, g = 0, u = 0, e[NC] = {0}; RADE_COMP c = {0, 0};
    /* A strong neighbor beside the band gets into every carrier: then the band filter first, else the network takes the signal as it is */
    RADE_COMP clean[SYM];
    if (r->r.side > 0) {
        const rade_bpf *f = &r->r.bpf; RADE_COMP h[RADE_BPF_NTAP]; const int half = (RADE_BPF_NTAP - 1) / 2;
        for (int i = 0; i < RADE_BPF_NTAP; i++) h[i] = rade_cscale(rade_cexp(f->alpha * (half - i)), f->h[i] * r->r.side);
        for (int n = 0; n < SYM; n++) {
            RADE_COMP s = rade_cscale(raw[n], 1 - r->r.side);
            for (int i = 0; i < RADE_BPF_NTAP; i++) s = rade_cadd(s, rade_cmul(raw[n + i - half], h[i]));
            clean[n] = s;
        }
        raw = clean;
    }
    for (int k = 0; k < 2; k++) {
        RADE_COMP y[M];
        for (int n = 0; n < M; n++) { float a = (float)-fmod(r->ph + w * (win[k] + n), 2 * PI); y[n] = rade_cmul(raw[win[k] + n], rade_cexp(a)); }
        for (int i = 0; i < NC + 2; i++) {
            RADE_COMP s = {0, 0}; for (int n = 0; n < M; n++) { s.real += y[n].real * r->bank[i][n].real - y[n].imag * r->bank[i][n].imag; s.imag += y[n].real * r->bank[i][n].imag + y[n].imag * r->bank[i][n].real; }
            double a = -2 * PI * (1000.0 + 62.5 * i) * (win[k] - CP) / RADE_FS; s = rade_cmul(s, rade_cexp((float)fmod(a, 2 * PI)));
            if (i == 0 || i == NC + 1) g += rade_cabs2(s) / 4; else { e[i - 1] += rade_cabs2(s) / 2; z[k * 2 * NC + 2 * i - 2] = s.real; z[k * 2 * NC + 2 * i - 1] = s.imag; }
        }
    }
    /* A carrier that towers over the others is not RADE but somebody else in it: to the network it becomes a faded one */
    float t[NC];
    for (int i = 0; i < NC; i++) { r->loud1[i] = r->n ? r->loud1[i] + TOWER_A * (e[i] - r->loud1[i]) : e[i]; int j = i; for (; j > 0 && t[j - 1] > r->loud1[i]; j--) t[j] = t[j - 1]; t[j] = r->loud1[i]; }
    for (int i = 0; i < NC; i++) {
        float a = (r->r.part ? TOWER : TOWER_FAR) * t[NC / 2 - 1] / (r->loud1[i] + 1e-20f); a = a < 1 ? a : 1; p += e[i] * a * a / NC;
        for (int k = 0; k < 2; k++) { z[k * 2 * NC + 2 * i] *= a; z[k * 2 * NC + 2 * i + 1] *= a; }
    }
    r->ph = fmod(r->ph + w * SYM, 2 * PI); p += 1e-12f; g += 1e-12f;
    for (int n = 0; n < CP; n++) { RADE_COMP q = rade_cmul(b[n], rade_cconj(b[n + M])); c.real += q.real; c.imag += q.imag; u += (rade_cabs2(b[n]) + rade_cabs2(b[n + M])) / 2; }
    c = rade_cmul(c, rade_cexp((float)fmod(w * M, 2 * PI))); u += 1e-12f;
    if (!r->n) { r->avg = p; r->sg = g; r->sc = c; r->se = u; }
    r->n++; float f = 1.0f / r->n, fa = f > .02f ? f : .02f, fb = f > .05f ? f : .05f;
    r->avg += (p - r->avg) * fa; r->sg += (g - r->sg) * fb; r->sc.real += (c.real - r->sc.real) * fb; r->sc.imag += (c.imag - r->sc.imag) * fb; r->se += (u - r->se) * fb;
    float s = 1 / sqrtf(r->avg), *q = z + 4 * NC; for (int i = 0; i < 4 * NC; i++) z[i] *= s;
    q[0] = lg(p, r->avg); q[1] = lg(g, p) / 2; q[2] = c.real / u; q[3] = rade_cabs(r->sc) / r->se; q[4] = lg(r->sg, r->avg) / 2;
    for (int i = 0; i < NVAL; i++) z[i] = z[i] > 8 ? 8 : z[i] < -8 ? -8 : z[i];
}

int rx2_process(rx2 *r, const float *in, float *out) {
    RADE_COMP x[RX2_IN_MAX]; float none[RADE_V2_FEATURES_OUT]; int nin = rx2_nin(r), was = rx2_sync(r), got, n = 0;
    for (int i = 0; i < nin; i++) { x[i].real = in[i]; x[i].imag = 0; }
    got = rade_rx_v2_process(&r->r, none, x); r->fed += nin;
    if (was) { memcpy(r->z[0], r->z[1], sizeof r->z[0]); symbol(r, r->z[1]); r->have++; r->since++; r->want = present(r); }
    if ((got & 1) && r->t.w) r->bit = text_frame(&r->t, r->r.az_hat);
    if ((got & 1) && r->have > 1) {
        float z[VO_NIN]; memcpy(z, r->z[0], sizeof z);
        if (r->playing && r->since != 2) voice_restart(r->v);           /* it had taken the wrong symbol for the first */
        voice_frame(r->v, z, out); if (!r->playing) r->loud = 1;
        for (int i = 0; i < VO_OUT; i++) { r->loud += (r->want - r->loud) * .0006f; out[i] *= r->loud; }
        r->start = r->fed - r->r.sym_back - SYM; r->playing = 1; r->since = 0; n = VO_OUT;
    }
    if (!rx2_sync(r)) {
        if (r->playing) { static const float zero[VO_NIN]; for (int i = 0; i < 3; i++, n += VO_OUT) voice_frame(r->v, zero, out + n); voice_reset(r->v); }      /* what is still inside */
        r->playing = r->have = r->since = r->n = 0; r->ph = 0;
    }
    return n;
}
