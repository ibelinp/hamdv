/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
#include "text.h"
#include "mul.h"
#include <math.h>

void text_init(text *t, const float *w) { memset(t, 0, sizeof *t); t->w = w; }

static const float *layer(const float *w, int in, int out, int bias, const float *x, float *y) {
    lin l = {in, out, w, bias ? w + in * out : NULL}; mul(&l, x, y); return w + in * out + (bias ? out : 0);
}
static float sigm(float x) { return 1.0f / (1.0f + expf(-x)); }

float text_frame(text *t, const float cells[TX_IN]) {
    enum { N = TX_W1 }; float x[TX_WIDE], a[3 * N], b[3 * N], y[N], o; const float *w = layer(t->w, TX_IN, N, 1, cells, x); int have = N;
    for (int i = 0; i < N; i++) x[i] = tanhf(x[i]);
    for (int k = 0; k < 5; k++) {
        float *h = t->h[k], c[TX_W2];                           /* recurrent layer; a, b: reset, update, new */
        w = layer(w, have, 3 * N, 1, x, a); w = layer(w, N, 3 * N, 1, h, b);
        for (int i = 0; i < N; i++) { float r = sigm(a[i] + b[i]), z = sigm(a[N + i] + b[N + i]), n = tanhf(a[2 * N + i] + r * b[2 * N + i]); h[i] = (1 - z) * n + z * h[i]; }
        w = layer(w, N, N, 0, h, y);
        for (int i = 0; i < N; i++) x[have + i] = h[i] * sigm(y[i]);
        have += N;
        w = layer(w, have, TX_W2, 1, t->past[k], c); { float d[TX_W2]; w = layer(w, have, TX_W2, 0, x, d); memcpy(t->past[k], x, sizeof(float) * have); for (int i = 0; i < TX_W2; i++) x[have + i] = tanhf(c[i] + d[i]); }
        have += TX_W2;
    }
    layer(w, TX_WIDE, 1, 1, x, &o); return o;
}
