/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
#ifndef MUL_H
#define MUL_H
#include <string.h>

/* A matrix is stored input by input, so that a product is a sum of rows: compilers turn that into vector code by themselves. */
typedef struct { int in, out; const float *w, *b; } lin;

static void mul(const lin *l, const float *x, float *y) {
    int n = l->out; const float *w = l->w;
    if (l->b) memcpy(y, l->b, sizeof(float) * n); else memset(y, 0, sizeof(float) * n);
    int j = 0;
    for (; j + 4 <= l->in; j += 4, w += 4 * n) {
        float a = x[j], b = x[j + 1], c = x[j + 2], d = x[j + 3]; const float *p = w, *q = w + n, *r = w + 2 * n, *s = w + 3 * n;
        for (int i = 0; i < n; i++) y[i] += a * p[i] + b * q[i] + c * r[i] + d * s[i];
    }
    for (; j < l->in; j++, w += n) { float a = x[j]; for (int i = 0; i < n; i++) y[i] += a * w[i]; }
}

#endif
