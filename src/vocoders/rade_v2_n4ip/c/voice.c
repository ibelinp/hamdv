/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
#include "voice.h"
#include "mul.h"
#include "text.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI    3.14159265358979323846
#define HOP   160
#define NWIN  640
#define NBIN  321
#define UP    4             /* frames of 10 ms per frame of 40 ms */
#define KERN  7
#define SPAN  100           /* frames of 40 ms the attention looks back on */
#define HEADS 8
#define PBINS 181
#define DMAX  512
#define NMAX  16            /* layers of a kind */
#define NHARM 138           /* multiples of 55 Hz under 7600 */
#define VOICED_ABOVE (-2.0f)

typedef struct { const float *s, *o; } lnorm;
typedef struct { const float *dw, *db, *g; lnorm n; lin f1, f2; float *past; } block;             /* past: the last KERN - 1 inputs */
typedef struct { const float *g, *age; lnorm n; lin qkv, out; float *k, *v; int at, have; } recall; /* k, v: rings of SPAN */

struct voice {
    float *w; int d1, n1, d2, n2, noise;
    lin inp, up, out, hout, pit, voi; lnorm norm;
    recall rc[NMAX]; block b1[NMAX], b2[NMAX];
    float *state; size_t nstate;
    float co[NBIN][NWIN], si[NBIN][NWIN], win[NWIN];
    float wave[NWIN], ola[NWIN]; double ph, f0; int begun; uint32_t rnd;
    const float *syncw, *textw;
};

static void norm(const lnorm *l, const float *x, float *y, int n) {
    float m = 0, v = 0;
    for (int i = 0; i < n; i++) m += x[i];
    m /= n;
    for (int i = 0; i < n; i++) v += (x[i] - m) * (x[i] - m);
    v = 1.0f / sqrtf(v / n + 1e-5f);
    for (int i = 0; i < n; i++) y[i] = (x[i] - m) * v * l->s[i] + l->o[i];
}

static float gelu(float x) { return 0.5f * x * (1.0f + erff(x * 0.70710678f)); }

static void run_block(block *b, float *x, int d) {
    float y[DMAX], z[DMAX], h[3 * DMAX];
    memcpy(y, b->db, sizeof(float) * d);
    for (int t = 0; t < KERN; t++) {                                  /* dw: KERN rows of d, oldest first */
        const float *p = t < KERN - 1 ? b->past + t * d : x, *w = b->dw + t * d;
        for (int i = 0; i < d; i++) y[i] += w[i] * p[i];
    }
    memmove(b->past, b->past + d, sizeof(float) * d * (KERN - 2)); memcpy(b->past + (KERN - 2) * d, x, sizeof(float) * d);
    norm(&b->n, y, z, d); mul(&b->f1, z, h);
    for (int i = 0; i < b->f1.out; i++) h[i] = gelu(h[i]);
    mul(&b->f2, h, y);
    for (int i = 0; i < d; i++) x[i] += b->g[i] * y[i];
}

static void run_recall(recall *r, float *x, int d) {
    float z[DMAX], q[3 * DMAX], y[DMAX]; const int e = d / HEADS; const float sc = 1.0f / sqrtf((float)e);
    norm(&r->n, x, z, d); mul(&r->qkv, z, q);
    memcpy(r->k + r->at * d, q + d, sizeof(float) * d); memcpy(r->v + r->at * d, q + 2 * d, sizeof(float) * d);
    if (r->have < SPAN) r->have++;
    for (int h = 0; h < HEADS; h++) {
        float a[SPAN], top = -1e30f, sum = 0, *o = y + h * e;
        for (int t = 0; t < r->have; t++) {
            const float *k = r->k + ((r->at - t + SPAN) % SPAN) * d + h * e; float s = 0;
            for (int i = 0; i < e; i++) s += q[h * e + i] * k[i];
            a[t] = s * sc + r->age[h * SPAN + t]; if (a[t] > top) top = a[t];
        }
        for (int t = 0; t < r->have; t++) sum += a[t] = expf(a[t] - top);
        memset(o, 0, sizeof(float) * e);
        for (int t = 0; t < r->have; t++) { const float *v = r->v + ((r->at - t + SPAN) % SPAN) * d + h * e; float g = a[t] / sum; for (int i = 0; i < e; i++) o[i] += g * v[i]; }
    }
    r->at = (r->at + 1) % SPAN; mul(&r->out, y, z);
    for (int i = 0; i < d; i++) x[i] += r->g[i] * z[i];
}

/* 10 ms: features of the network to the next 160 samples */
static void sound(voice *v, const float *x, float *out) {
    float o[2 * NBIN], q[2 * NBIN], p[PBINS], vo, re[NBIN], im[NBIN], h[DMAX];
    norm(&v->norm, x, h, v->d2); mul(&v->out, h, o); mul(&v->pit, h, p); mul(&v->voi, h, &vo);
    int best = 0; double sw = 0, sp = 0;
    for (int i = 1; i < PBINS; i++) if (p[i] > p[best]) best = i;
    for (int i = best - 4; i <= best + 4; i++) if (i >= 0 && i < PBINS) { double w = exp(p[i] - p[best]); sw += w; sp += w * (5.78135971352466 + i / 60.0); }      /* log2 55, 20 cents apart */
    double f = exp2(sp / sw), f0 = v->begun ? v->f0 : f; v->begun = 1;

    /* the harmonics, phase carried on */
    memmove(v->wave, v->wave + HOP, sizeof(float) * (NWIN - HOP));
    for (int n = 0; n < HOP; n++) {
        double fs = f0 + (f - f0) * (n + 1) / HOP; v->ph = fmod(v->ph + 2 * PI / 16000 * fs, 2 * PI);
        int top = (int)(7600.0 / fs); if (top > NHARM) top = NHARM;
        if (top * fs >= 7600.0) top--;
        double c = cos(v->ph), a = 1, b = c, s = 0;                   /* cos of multiples from the two before */
        for (int k = 0; k < top; k++) { s += b; double t = 2 * c * b - a; a = b; b = t; }
        v->wave[NWIN - HOP + n] = (float)(s * (4.0 / NWIN));
    }
    v->f0 = f;

    int voiced = vo > VOICED_ABOVE;
    for (int i = 0; i < NBIN; i++) {
        float m = expf(fminf(o[i], 7.0f)) - 1e-2f, a = o[NBIN + i];
        if (voiced && v->noise) { v->rnd ^= v->rnd << 13; v->rnd ^= v->rnd >> 17; v->rnd ^= v->rnd << 5; a += (float)(2 * PI) * (v->rnd >> 8) / 16777216.0f; }
        re[i] = m * cosf(a); im[i] = m * sinf(a);
    }
    if (voiced) {
        float y[NWIN]; mul(&v->hout, h, q);
        for (int n = 0; n < NWIN; n++) y[n] = v->wave[n] * v->win[n];
        for (int i = 0; i < NBIN; i++) {
            float er = 0, ei = 0, g = expf(fminf(q[i], 7.0f)) - 1e-2f, gr = g * cosf(q[NBIN + i]), gi = g * sinf(q[NBIN + i]);
            const float *c = v->co[i], *s = v->si[i]; float r4[8] = {0}, i4[8] = {0};
            for (int n = 0; n < NWIN; n += 8) for (int j = 0; j < 8; j++) { r4[j] += c[n + j] * y[n + j]; i4[j] -= s[n + j] * y[n + j]; }
            for (int j = 0; j < 8; j++) { er += r4[j]; ei += i4[j]; }
            re[i] += gr * er - gi * ei; im[i] += gr * ei + gi * er;
        }
    }
    float y[NWIN] = {0};
    for (int i = 0; i < NBIN; i++) { float u = i && i < NBIN - 1 ? 2.0f : 1.0f, a = re[i] * u, b = im[i] * u; const float *c = v->co[i], *s = v->si[i]; for (int n = 0; n < NWIN; n++) y[n] += a * c[n] - b * s[n]; }
    for (int n = 0; n < NWIN; n++) v->ola[n] += y[n] * v->win[n] * (1.0f / NWIN / 2.0f);
    memcpy(out, v->ola, sizeof(float) * HOP); memmove(v->ola, v->ola + HOP, sizeof(float) * (NWIN - HOP)); memset(v->ola + NWIN - HOP, 0, sizeof(float) * HOP);
}

void   voice_frame(voice *v, const float in[VO_NIN], float out[VO_OUT]) {
    float x[DMAX], u[UP * DMAX];
    mul(&v->inp, in, x);
    for (int i = 0; i < v->n1; i++) { run_recall(&v->rc[i], x, v->d1); run_block(&v->b1[i], x, v->d1); }
    mul(&v->up, x, u);
    for (int t = 0; t < UP; t++) { float *h = u + t * v->d2; for (int i = 0; i < v->n2; i++) run_block(&v->b2[i], h, v->d2); sound(v, h, out + t * HOP); }
}

void voice_reset(voice *v) { voice_restart(v); memset(v->ola, 0, sizeof v->ola); }

void voice_restart(voice *v) {
    memset(v->state, 0, sizeof(float) * v->nstate); memset(v->wave, 0, sizeof v->wave);
    for (int i = 0; i < v->n1; i++) v->rc[i].at = v->rc[i].have = 0;
    v->ph = 0; v->begun = 0; v->rnd = 0x9e3779b9u;
}

void voice_noise(voice *v, int on) { v->noise = on; }
const float *voice_sync_weights(const voice *v) { return v->syncw; }
const float *voice_text_weights(const voice *v) { return v->textw; }
void voice_close(voice *v) { if (v) { free(v->w); free(v->state); free(v); } }

static const float *take(const float **p, size_t n) { const float *q = *p; *p += n; return q; }
static lin   get_lin(const float **p, int in, int out) { lin l = {in, out, NULL, NULL}; l.w = take(p, (size_t)in * out); l.b = take(p, out); return l; }
static lnorm get_norm(const float **p, int d) { lnorm l; l.s = take(p, d); l.o = take(p, d); return l; }
static block get_block(const float **p, int d, float **s) {
    block b; b.dw = take(p, KERN * d); b.db = take(p, d); b.n = get_norm(p, d); b.f1 = get_lin(p, d, 3 * d); b.f2 = get_lin(p, 3 * d, d); b.g = take(p, d); b.past = *s; *s += (KERN - 1) * d; return b;
}

static float half(uint16_t h) {                                       /* 16 bit float */
    int e = h >> 10 & 31, m = h & 1023; float f = e ? ldexpf((float)(m + 1024), e - 25) : ldexpf((float)m, -24); return h >> 15 ? -f : f;
}

/* File: "R2V1", then little-endian int32 bits (16 or 32), d1, n1, d2, n2, number of values; then the values. */
voice *voice_open(const char *path) {
    FILE *f = fopen(path, "rb"); unsigned char h[28]; int32_t q[6]; voice *v = NULL;
    if (!f) return NULL;
    if (fread(h, 1, 28, f) != 28 || memcmp(h, "R2V1", 4)) goto bad;
    for (int i = 0; i < 6; i++) q[i] = (int32_t)(h[4 + 4 * i] | (uint32_t)h[5 + 4 * i] << 8 | (uint32_t)h[6 + 4 * i] << 16 | (uint32_t)h[7 + 4 * i] << 24);
    int d1 = q[1], n1 = q[2], d2 = q[3], n2 = q[4]; size_t n = (size_t)q[5];
    if ((q[0] != 16 && q[0] != 32) || d1 < HEADS || d1 > DMAX || d1 % HEADS || d2 < 1 || d2 > DMAX || n1 < 1 || n1 > NMAX || n2 < 1 || n2 > NMAX) goto bad;
    size_t blk1 = (size_t)(6 * d1 * d1 + KERN * d1 + 8 * d1), blk2 = (size_t)(6 * d2 * d2 + KERN * d2 + 8 * d2), rec = (size_t)(4 * d1 * d1 + 7 * d1 + HEADS * SPAN);
    size_t want = (size_t)(VO_NIN + 1) * d1 + n1 * (blk1 + rec) + (size_t)(d1 + 1) * UP * d2 + n2 * blk2 + 2 * d2 + (size_t)(d2 + 1) * (4 * NBIN + PBINS + 1) + VO_SYNCW;
    if ((n != want && n != want + TX_NW) || !(v = calloc(1, sizeof *v)) || !(v->w = malloc(sizeof(float) * n))) goto bad;
    for (size_t i = 0; i < n; i++) {
        unsigned char b[4]; if (fread(b, 1, q[0] / 8, f) != (size_t)q[0] / 8) goto bad;
        if (q[0] == 16) v->w[i] = half((uint16_t)(b[0] | b[1] << 8)); else { uint32_t u = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; memcpy(&v->w[i], &u, 4); }
    }
    v->d1 = d1; v->n1 = n1; v->d2 = d2; v->n2 = n2; v->noise = 1;
    v->nstate = (size_t)n1 * ((KERN - 1) * d1 + 2 * SPAN * d1) + (size_t)n2 * (KERN - 1) * d2;
    if (!(v->state = malloc(sizeof(float) * v->nstate))) goto bad;
    const float *p = v->w; float *s = v->state;
    v->inp = get_lin(&p, VO_NIN, d1);
    for (int i = 0; i < n1; i++) {
        recall *r = &v->rc[i]; r->age = take(&p, HEADS * SPAN); r->n = get_norm(&p, d1); r->qkv = get_lin(&p, d1, 3 * d1); r->out = get_lin(&p, d1, d1); r->g = take(&p, d1); r->k = s; s += SPAN * d1; r->v = s; s += SPAN * d1;
        v->b1[i] = get_block(&p, d1, &s);
    }
    v->up = get_lin(&p, d1, UP * d2);
    for (int i = 0; i < n2; i++) v->b2[i] = get_block(&p, d2, &s);
    v->norm = get_norm(&p, d2); v->out = get_lin(&p, d2, 2 * NBIN); v->hout = get_lin(&p, d2, 2 * NBIN); v->pit = get_lin(&p, d2, PBINS); v->voi = get_lin(&p, d2, 1); v->syncw = take(&p, VO_SYNCW); v->textw = n > want ? p : NULL;
    for (int k = 0; k < NBIN; k++) for (int i = 0; i < NWIN; i++) { v->co[k][i] = (float)cos(2 * PI * ((k * i) % NWIN) / NWIN); v->si[k][i] = (float)sin(2 * PI * ((k * i) % NWIN) / NWIN); }
    for (int i = 0; i < NWIN; i++) v->win[i] = (float)(0.5 - 0.5 * cos(2 * PI * i / NWIN));
    fclose(f); voice_reset(v); return v;
bad:
    fclose(f); voice_close(v); return NULL;
}
