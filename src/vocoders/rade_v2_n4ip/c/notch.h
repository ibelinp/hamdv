/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
/* Sizes, limits and state of the automatic notch (notch.inc). */
#ifndef NOTCH_H
#define NOTCH_H

#define NT_FS 8000
#define NT_LOG 12
#define NT_N (1 << NT_LOG)        /* spectrum over 0.5 s, bins of 2 Hz */
#define NT_HOP (NT_N / 2)
#define NT_MAX 4                  /* lines at a time */
#define NT_SIDE 50                /* bins either side that a line is compared with */
#define NT_ON 90.0f               /* power over theirs: seen twice running */
#define NT_SURE 200.0f            /* or once */
#define NT_OFF 16.0f
#define NT_MU 8e-4f               /* 1 Hz to either side */
/* RADE's own signal makes lines too, up to 53 dB where the speaker is silent, always several of them and a multiple of 25 Hz apart (its frames are 40 ms).
 * So a line must also stand out over the third strongest of those that lie on its own 25 Hz grid (RADE's own reach 11 dB twice running, 20 dB once). */
#define NT_GRID 25.0
#define NT_OVER 18.0f             /* seen twice running */
#define NT_OVER_SURE 100.0f       /* or once */
#define NT_LOW 10.0f              /* what lies lower counts as this */
#define NT_PEAKS 256

typedef struct { float re, im; } nt_cpx;
typedef struct { int on; double f, rate; nt_cpx a, w, d; } line_t;
typedef struct { float x[NT_N]; int fill; double seen[NT_MAX]; line_t l[NT_MAX]; } notch_t;

#endif
