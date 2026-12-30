/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
/* Automatic notch in front of the receiver: a steady carrier on top of the signal is found and subtracted.
 * The rest of the receiver takes the noise to be alike on all carriers, and one strong line upsets that.
 * Without such a line the audio passes through unchanged, and there is never any delay. */

#include "notch.h"

static int nt_cmp(const void *a, const void *b) { float d = *(const float *)a - *(const float *)b; return (d > 0) - (d < 0); }

static void nt_fft(nt_cpx *v) {
    for (int i = 1, j = 0; i < NT_N; i++) {
        int b = NT_N >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j ^= b;
        if (i < j) { nt_cpx t = v[i]; v[i] = v[j]; v[j] = t; }
    }
    for (int n = 2; n <= NT_N; n <<= 1) {
        double p = -2 * M_PI / n;
        for (int k = 0; k < n / 2; k++) {
            float c = (float)cos(p * k), s = (float)sin(p * k);
            for (int i = k; i < NT_N; i += n) {
                nt_cpx *a = v + i, *b = a + n / 2, t = {b->re * c - b->im * s, b->re * s + b->im * c};
                b->re = a->re - t.re; b->im = a->im - t.im; a->re += t.re; a->im += t.im;
            }
        }
    }
}

/* Median power of NT_SIDE bins from `from` on. */
static float nt_median(const float *p, int from) {
    float s[NT_SIDE];
    memcpy(s, p + from, sizeof s); qsort(s, NT_SIDE, sizeof *s, nt_cmp);
    return s[NT_SIDE / 2];
}

static void nt_look(notch_t *q) {
    static const int lo = 600 * NT_N / NT_FS, hi = 2400 * NT_N / NT_FS;
    nt_cpx v[NT_N]; float p[NT_N / 2]; double seen[NT_MAX]; int ns = 0, np = 0, keep[NT_MAX] = {0}; double pf[NT_PEAKS]; float pr[NT_PEAKS];
    for (int i = 0; i < NT_N; i++) { v[i].re = q->x[i] * (float)(0.5 - 0.5 * cos(2 * M_PI * i / NT_N)); v[i].im = 0; }
    nt_fft(v);
    for (int i = 0; i < NT_N / 2; i++) p[i] = v[i].re * v[i].re + v[i].im * v[i].im;
    for (int i = lo; i < hi; i++) {
        if (p[i] <= p[i - 1] || p[i] < p[i + 1]) continue;
        float top = 0;                                   /* most peaks are far too low: no need to sort for them */
        for (int k = 4; k < 12; k++) top += p[i - k] + p[i + k];
        if (p[i] < top / 16 * 4) continue;
        float a = nt_median(p, i - 3 - NT_SIDE), b = nt_median(p, i + 4), r = p[i] / ((a > b ? a : b) + 1e-20f);   /* at the edge of the signal only one side counts */
        if (r < NT_LOW || np == NT_PEAKS) continue;
        int up = p[i + 1] > p[i - 1]; double m = sqrt((up ? p[i + 1] : p[i - 1]) / p[i]), f = (i + (up ? 1 : -1) * (2 * m - 1) / (m + 1)) * NT_FS / NT_N;
        pf[np] = f; pr[np++] = r;
    }
    for (int i = 0; i < np; i++) {
        double f = pf[i]; float r = pr[i], top[3] = {NT_LOW, NT_LOW, NT_LOW}; int k = 0, was = 0;
        if (r < NT_OFF) continue;
        while (k < NT_MAX && !(q->l[k].on && fabs(q->l[k].f - f) < 5)) k++;
        if (k < NT_MAX) {                                /* one we have: follow it */
            line_t *l = q->l + k;
            if (!keep[k]) { keep[k] = 1; l->rate += 0.4 * (f - l->f - l->rate); l->f = f; f += 1.5 * l->rate; l->d.re = (float)cos(2 * M_PI * f / NT_FS); l->d.im = (float)sin(2 * M_PI * f / NT_FS); }   /* measured half a window ago, used for the next */
            continue;
        }
        for (int j = 0; j < np; j++) {                   /* the three strongest others on its grid */
            double d = pf[j] - f; float q3 = pr[j];
            if (fabs(d) < 10 || fabs(d - NT_GRID * floor(d / NT_GRID + 0.5)) > 2) continue;
            for (int m = 0; m < 3; m++) if (q3 > top[m]) { float t = top[m]; top[m] = q3; q3 = t; }
        }
        if (r < NT_ON || r < NT_OVER * top[2]) continue;
        for (int j = 0; j < NT_MAX; j++) if (fabs(q->seen[j] - f) < 2) was = 1;
        if (ns < NT_MAX) seen[ns++] = f;
        if (!was && (r < NT_SURE || r < NT_OVER_SURE * top[2])) continue;
        for (k = 0; k < NT_MAX && (q->l[k].on || keep[k]); k++) {}
        if (k == NT_MAX) continue;
        line_t *l = q->l + k; double sr = 0, si = 0, sw = 0; const int n = NT_N / 4;    /* strength and phase now, from the last 0.13 s */
        for (int j = 0; j < n; j++) { double w = 0.5 - 0.5 * cos(2 * M_PI * (j + .5) / n), t = 2 * M_PI * f * (j - n) / NT_FS; sr += w * q->x[NT_N - n + j] * cos(t); si -= w * q->x[NT_N - n + j] * sin(t); sw += w; }
        keep[k] = l->on = 1; l->f = f; l->rate = 0; l->a.re = (float)(sr / sw); l->a.im = (float)(si / sw); l->w.re = 1; l->w.im = 0;
        l->d.re = (float)cos(2 * M_PI * f / NT_FS); l->d.im = (float)sin(2 * M_PI * f / NT_FS);
    }
    for (int k = 0; k < NT_MAX; k++) { if (!keep[k]) q->l[k].on = 0; q->seen[k] = k < ns ? seen[k] : -99; }
}

static float notch(notch_t *q, float x) {
    q->x[NT_HOP + q->fill++] = x;
    float e = x;
    for (int k = 0; k < NT_MAX; k++) if (q->l[k].on) e -= 2 * (q->l[k].a.re * q->l[k].w.re - q->l[k].a.im * q->l[k].w.im);
    for (int k = 0; k < NT_MAX; k++) if (q->l[k].on) {
        line_t *l = q->l + k; float c = l->w.re, s = l->w.im;
        l->a.re += NT_MU * e * c; l->a.im -= NT_MU * e * s;
        l->w.re = c * l->d.re - s * l->d.im; l->w.im = c * l->d.im + s * l->d.re;
        float g = 1.5f - 0.5f * (l->w.re * l->w.re + l->w.im * l->w.im); l->w.re *= g; l->w.im *= g;
    }
    if (q->fill == NT_HOP) { nt_look(q); memcpy(q->x, q->x + NT_HOP, sizeof(float) * NT_HOP); q->fill = 0; }
    return e;
}
