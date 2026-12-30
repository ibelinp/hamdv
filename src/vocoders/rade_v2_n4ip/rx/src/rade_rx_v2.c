/*---------------------------------------------------------------------------*\

  rade_rx_v2.c

  RADE V2 receiver: rate-Fs IQ samples in, speech features out.
  C port of rx2.py / RADEv2Receiver.

\*---------------------------------------------------------------------------*/

/*
  Copyright (C) 2025 David Rowe

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:

  - Redistributions of source code must retain the above copyright
  notice, this list of conditions and the following disclaimer.

  - Redistributions in binary form must reproduce the above copyright
  notice, this list of conditions and the following disclaimer in the
  documentation and/or other materials provided with the distribution.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
  ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
  A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR
  CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
  EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
  PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
  PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
  LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
  NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#ifndef RADE_NO_OPUS
#include "config.h"
#include "cpu_support.h"
#endif

#include "rade_rx_v2.h"
#include "rade_v2_constants.h"
#include "rade_dsp.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <float.h>

#include "notch.inc"

/* The non-finite input guard tests float bit patterns, which assumes IEEE 754
   binary32 floats (true on all supported platforms).  Fast math options let the
   compiler assume NaN/Inf never occur, which can break other DSP code too. */
_Static_assert(sizeof(float) == 4 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
               "rade_c requires IEEE 754 binary32 float");
#if defined(__FAST_MATH__) || defined(_M_FP_FAST)
#error "rade_c must not be built with fast math (-ffast-math, -Ofast, /fp:fast)"
#endif

/* NaN or Inf: exponent bits all ones.  A bit test rather than isfinite() so it
   can't be optimised away; independent of byte order. */
static int is_nonfinite(float x) {
    uint32_t u;
    memcpy(&u, &x, sizeof(u));
    return (u & 0x7f800000u) == 0x7f800000u;
}

/*---------------------------------------------------------------------------*\
                            CONSTANTS
\*---------------------------------------------------------------------------*/

#define ALPHA      0.95f    /* Ry_smooth IIR coefficient                     */
#define FBETA      0.99f    /* freq_offset IIR coefficient */
#define BETA       0.999f   /* delta_hat / freq_offset IIR coefficient       */

/* PI (type 2) timing loop, matches radae_v2.py/rx2.py defaults */
#define TIMING_KP           0.002f   /* proportional gain                  */
#define TIMING_KI           2E-6f    /* integral gain                      */
#define TIMING_RATE_MAX_PPM 250.0f   /* clamp on tracked clock offset      */
#define TSIG       0.38f    /* Signal-detection threshold on |Ry_smooth|     */
#define TSIN       4.0f     /* Sine-wave detection ratio threshold            */
#define TEOO       0.75f    /* EOO smoothed sparsity threshold                */
#define ALPHA_EOO  0.70f    /* IIR coefficient for EOO smoother               */

/* SNR estimation: BPF bandwidth relative to 3 kHz reference               */
/* B_bpf = 1.2 * (w[Nc-1] - w[0]) * Fs / (2*pi)                           */
/* For Nc=14 carriers spaced 62.5 Hz: B_bpf ≈ 975 Hz                       */
/* snr_offset_dB = 10*log10(3000 / B_bpf)                                  */
/* These match radae_v2.py defaults.                                         */
#define SNR_CORR_A  1.24392558f
#define SNR_CORR_B  3.33253932f

/* Weak signals. The mean of the prefix correlation is S/(S+N) in the band of the signal, so TSIG lets go at -7 dB in 3 kHz.
   Smoothed over 2 s the noise in it is small enough to see signals several dB weaker. */
#define WEAK_ALPHA 0.98f
#define WEAK_ON    0.24f      /* idle: there is a signal, WEAK_RUN symbols running */
#define WEAK_RUN   10
#define WEAK_HOLD  0.17f      /* sync: it is still there */
#define WEAK_NEAR  16.0f      /* sync: samples either side of the tracked timing that count */
/* What the encoder sends changes little from frame to frame, so the signal is also like itself one frame before. That uses all
   samples, not only the prefix, and tells more than the prefix does: both together find signals down to -12 dB in 3 kHz. */
#define BOTH_FRAME 2.8f       /* weight of the frame correlation next to the prefix */
#define BOTH_CP    0.10f      /* idle: the prefix alone at least this, */
#define BOTH_F     0.05f      /* and the frame correlation this */
#ifndef BOTH_ON
#define BOTH_ON    0.36f      /* idle: there is a signal; noise alone gives .08, seldom over .25 */
#endif
#ifndef BOTH_PLACE
#define BOTH_PLACE 5.0f       /* idle, weak: weight of the frame correlation for the place */
#endif
#ifndef BOTH_HOME
#define BOTH_HOME  0.15f      /* and preference for k = 0: real stations are within some 10 Hz */
#endif
#define SURE_FULL  -0.08f     /* idle, weak: least fill of the carriers, */
#define SURE_HALF  1.5f       /* most likeness half a frame back, against that of a whole frame, */
#define SURE_NET   0.05f      /* least lean of the frame sync network */
#ifndef LEAN
#define LEAN       0.06f      /* sync, weak: the network must lean at least this much to one order; real signals .12 and more after a second */
#endif
#define LEAN_NEW   50         /* from so many symbols on; */
#ifndef LEAN_RUN
#define LEAN_RUN   60         /* so many in a row without it: there is no signal */
#endif
#define BOTH_ELSE  0.10f      /* sync, weak: the prefix is stronger by this at another timing, WEAK_RUN symbols running: start again */
#ifndef BOTH_HOLD
#define BOTH_HOLD  0.22f      /* sync: it is still there */
#endif

/* On HF two paths more than the prefix apart take turns in being the strongest. That is not a new
   station: the receiver hops to the other path and keeps tuning, place and the order of the symbols.
   And a station that is lost and comes back soon on the same frequency has not moved by whole carriers. */
#define HOP_KEEP   0.02f      /* what counts of the order of the symbols after a hop: as after 20 symbols */
#define HOP_SEEN   60         /* symbols after a hop when their order is beyond doubt */
#define HOP_NEAR   12         /* samples: the same two paths */
#define BACK_TIME  500        /* symbols a station is remembered */
#define BACK_NEAR  8.0f       /* Hz, whole carriers left out */
#define BACK_SURE  0.2f       /* preference for the place it had */

/* Timing adjustment threshold (sym_len / 4 = 40) */
#define TIMING_SHIFT  (RADE_V2_SYM_LEN / 4)

/* Wrong carrier detector, matches radae_v2.py (see update_wrong_k()) */
#define WK_T          0.08f    /* idle: veto acquisition when rho is below this        */
#define WK_SYNC_ALPHA 0.96f    /* sync: IIR coeff for smoothed rho (~0.5 s)            */
#define WK_SYNC_T     -0.05f   /* sync: drop to idle when smoothed rho is below this   */
#define DIR_T         1.0f     /* mistune: threshold on |slope - bias| (deg/sample)    */
#define DIR_NMIN      50       /* mistune: min symbols of evidence                     */
#define DIR_TIMEOUT   100      /* mistune: symbols after last veto/drop it stays active */

/*---------------------------------------------------------------------------*\
                           INITIALIZATION
\*---------------------------------------------------------------------------*/

int rade_rx_v2_init(rade_rx_v2_state *rx, int bpf_en) {
    memset(rx, 0, sizeof(*rx));

#ifndef RADE_NO_OPUS
    /* Load ML model weights */
    if (init_radedecv2(&rx->dec_model, radedecv2_arrays) != 0)
        return -1;
    if (init_radesync(&rx->sync_model, radesync_arrays) != 0)
        return -1;

    rade_init_decoder_v2(&rx->dec_state);
    rx->arch = opus_select_arch();
#endif

    /* Initialise sub-components */
    rade_v2_ofdm_init(&rx->ofdm);

    rx->timing_adj = 1;
    rx->timing_pi  = 1;

    rx->notch_en = 1;
    rx->wide_en  = 1;
    rx->weak_en  = 1;
    rx->hop_en   = 1;

    /* BPF */
    rx->bpf_en = bpf_en;
    if (bpf_en) {
        /* B_bpf = 1.2 * carrier_bandwidth, centre = 1500 Hz */
        float w0 = rx->ofdm.w[0];
        float wN = rx->ofdm.w[RADE_V2_NC - 1];
        float bandwidth  = 1.2f * (wN - w0) * (float)RADE_FS / (2.0f * (float)M_PI);
        float centre     = (wN + w0) * (float)RADE_FS / (2.0f * (float)M_PI) / 2.0f;
        rx->bpf_centre   = centre;
        rade_bpf_init(&rx->bpf, RADE_BPF_NTAP, (float)RADE_FS, bandwidth, centre,
                      RADE_V2_SYM_LEN + RADE_BPF_NTAP);
        /* SNR offset: 10*log10(3000/B_bpf) */
        rx->snr_offset_dB = 10.0f * log10f(3000.0f / (bandwidth + 1e-12f));
    } else {
        /* Estimate offset based on nominal bandwidth */
        float Rs_dash = (float)RADE_FS / RADE_V2_M;
        float bandwidth = 1.2f * Rs_dash * (RADE_V2_NC - 1);
        rx->snr_offset_dB = 10.0f * log10f(3000.0f / (bandwidth + 1e-12f));
    }
    rx->snr_corr_a = SNR_CORR_A;
    rx->snr_corr_b = SNR_CORR_B;

    /* State machine */
    rx->state    = RADE_RX_V2_IDLE;
    rx->hangover = 75;
    rx->nin      = RADE_V2_SYM_LEN;

    /* AGC on by default. Target RMS is the nominal peak level (1.0) backed
       off by the ~3dB PAPR, matching radae_v2.py's agc_target. */
    rx->agc_en     = 1;
    rx->agc_target = 1.0f * powf(10.0f, -3.0f / 20.0f);
    rx->agc_power  = rx->agc_target * rx->agc_target;

    for (int c = 0; c < RADE_V2_NC + 2 * RADE_V2_WIDE_K; c++)
        for (int n = 0; n < RADE_V2_SYM_LEN; n++) {
            float w = rx->ofdm.w[0] + 2.0f * (float)M_PI * (float)(c - RADE_V2_WIDE_K) / RADE_V2_M;
            rx->band_w[c][n] = rade_cscale(rade_cexp(-w * n), 0.5f - 0.5f * cosf(2.0f * (float)M_PI * (n + 0.5f) / RADE_V2_SYM_LEN));
        }

    /* Phase rotator starts at 1+0j */
    rx->rx_phase.real = 1.0f;
    rx->rx_phase.imag = 0.0f;

    /* Wrong carrier detector on by default */
    rx->wrong_k_en = 1;
    rx->dir_bias   = RADE_V2_DIR_BIAS;
    float w_mean = 0.0f;
    for (int c = 0; c < RADE_V2_NC; c++) w_mean += rx->ofdm.w[c];
    w_mean /= RADE_V2_NC;
    rx->fc       = w_mean * (float)RADE_FS / (2.0f * (float)M_PI);
    rx->dir_last = -1000000;

    return 0;
}

/*---------------------------------------------------------------------------*\
                           QUERY FUNCTIONS
\*---------------------------------------------------------------------------*/

int rade_rx_v2_nin(const rade_rx_v2_state *rx) {
    return rx->nin;
}

int rade_rx_v2_nin_max(void) {
    return RADE_V2_SYM_LEN + TIMING_SHIFT;
}

int rade_rx_v2_n_features_out(void) {
    return RADE_V2_FEATURES_OUT;
}

/*---------------------------------------------------------------------------*\
                           AUTOCORRELATION
\*---------------------------------------------------------------------------*/

/* CP autocorrelation over sym_len offsets.
   For offset gamma: correlate y_cp = buf[sym_len+gamma-Ncp .. sym_len+gamma-1]
   with y_m = buf[sym_len+gamma-Ncp+M .. sym_len+gamma+M-1].
   Normalised result stored in Ry_norm, IIR-smoothed into Ry_smooth. */
static void compute_autocorr(rade_rx_v2_state *rx) {
    int M       = RADE_V2_M;
    int Ncp     = RADE_V2_NCP;
    int sym_len = RADE_V2_SYM_LEN;

    const RADE_COMP *buf = rx->part ? rx->part_buf : rx->rx_buf;
    for (int gamma = 0; gamma < sym_len; gamma++) {
        int idx = sym_len + gamma;
        /* y_cp: Ncp samples ending at rx_buf[idx-1] */
        /* y_m:  Ncp samples ending at rx_buf[idx+M-1] */
        RADE_COMP Ry    = {0.0f, 0.0f};
        float     D_cp  = 0.0f;
        float     D_m   = 0.0f;

        assert(idx - Ncp >= 0 && idx - Ncp + M + Ncp - 1 < RADE_V2_RX_BUF_SIZE);
        for (int k = 0; k < Ncp; k++) {
            RADE_COMP a = buf[idx - Ncp + k];
            RADE_COMP b = buf[idx - Ncp + M + k];
            /* Ry += a * conj(b) */
            Ry.real += a.real * b.real + a.imag * b.imag;
            Ry.imag += a.imag * b.real - a.real * b.imag;
            D_cp += a.real * a.real + a.imag * a.imag;
            D_m  += b.real * b.real + b.imag * b.imag;
        }
        float D = D_cp + D_m + 1e-12f;
        rx->Ry_norm[gamma].real = 2.0f * Ry.real / D;
        rx->Ry_norm[gamma].imag = 2.0f * Ry.imag / D;

        /* IIR smooth */
        rx->Ry_smooth[gamma].real = ALPHA * rx->Ry_smooth[gamma].real
                                    + (1.0f - ALPHA) * rx->Ry_norm[gamma].real;
        rx->Ry_smooth[gamma].imag = ALPHA * rx->Ry_smooth[gamma].imag
                                    + (1.0f - ALPHA) * rx->Ry_norm[gamma].imag;
    }
}

/*---------------------------------------------------------------------------*\
                           SIGNAL DETECTION
\*---------------------------------------------------------------------------*/

/* The input against itself one frame before, carrier by carrier. The two strongest do not count: a whistle or Morse is like itself too, but fills one or two. */
static float frame_place(const rade_rx_v2_state *rx, int k, float turn) {
    const RADE_COMP *a = &rx->band_a[k + RADE_V2_WIDE_K]; const float *p = &rx->band_p[k + RADE_V2_WIDE_K]; int i1 = -1, i2 = -1; float m1 = -1, m2 = -1, s = 0, q = 1e-12f;
    for (int c = 0; c < RADE_V2_NC; c++) {
        float m = rade_cabs(a[c]);
        if (m > m1) { m2 = m1; i2 = i1; m1 = m; i1 = c; } else if (m > m2) { m2 = m; i2 = c; }
    }
    for (int c = 0; c < RADE_V2_NC; c++) if (c != i1 && c != i2) { s += a[c].real * cosf(turn) - a[c].imag * sinf(turn); q += p[c]; }
    return (k % 2 ? -s : s) / q;                            /* an odd number of carriers away it is the other way around */
}
static void frame_listen(rade_rx_v2_state *rx, float f) {
    enum { L = RADE_V2_SYM_LEN, NS = RADE_V2_NC + 2 * RADE_V2_WIDE_K };
    for (int h = 0; h < 2; h++) {
        const RADE_COMP *y = &rx->raw_buf[RADE_V2_RAW_SIZE - L - h * L / 2];
        for (int c = 0; c < NS; c++) {
            RADE_COMP a = {0, 0}, b = {0, 0}, d = {0, 0};
            for (int n = 0; n < L; n++) { RADE_COMP w = rx->band_w[c][n]; a = rade_cadd(a, rade_cmul(y[n], w)); b = rade_cadd(b, rade_cmul(y[n - 2 * L], w)); d = rade_cadd(d, rade_cmul(y[n - L], w)); }
            RADE_COMP q = rade_cmul(a, rade_cconj(b)); float r = 0.5f * (1.0f - WEAK_ALPHA);
            rx->band_a[c].real += r * (q.real - rx->band_a[c].real); rx->band_a[c].imag += r * (q.imag - rx->band_a[c].imag);
            q = rade_cmul(a, rade_cconj(d)); rx->band_h[c].real += r * (q.real - rx->band_h[c].real); rx->band_h[c].imag += r * (q.imag - rx->band_h[c].imag);
            rx->band_p[c] += r * (0.5f * (rade_cabs2(a) + rade_cabs2(b)) - rx->band_p[c]);
        }
    }
    float turn = -2.0f * (float)M_PI * f * 2 * L / (float)RADE_FS;
    for (int k = -RADE_V2_WIDE_K; k <= RADE_V2_WIDE_K; k++) rx->frame_k[k + RADE_V2_WIDE_K] = frame_place(rx, k, turn);
    rx->frame_c = rx->frame_k[(rx->state == RADE_RX_V2_SYNC ? rx->wide_k : 0) + RADE_V2_WIDE_K];
    if (rx->state == RADE_RX_V2_IDLE && rx->wide_en) for (int k = 0; k < RADE_V2_WIDE_N; k++) if (rx->frame_k[k] > rx->frame_c) rx->frame_c = rx->frame_k[k];
}

/* Find argmax|Ry_smooth|, compute Ry_max/Ry_min, signal and sine flags.
   Also updates snr_est_dB. */
static void detect_signal(rade_rx_v2_state *rx, int *sig_det, int *sine_det) {
    int sym_len = RADE_V2_SYM_LEN;

    float max_val = -1.0f;
    float min_val =  1e30f;
    int   max_idx = 0;

    for (int g = 0; g < sym_len; g++) {
        float mag = sqrtf(rx->Ry_smooth[g].real * rx->Ry_smooth[g].real
                        + rx->Ry_smooth[g].imag * rx->Ry_smooth[g].imag);
        if (mag > max_val) { max_val = mag; max_idx = g; }
        if (mag < min_val) { min_val = mag; }
    }

    rx->delta_hat_g = max_idx;
    rx->Ry_max = max_val;
    rx->Ry_min = min_val;

    rx->weak_max = rx->weak_all = 0.0f;
    float weak_min = 1e30f;
    for (int g = 0; g < sym_len; g++) {
        rx->Ry_slow[g].real += (1.0f - WEAK_ALPHA) * (rx->Ry_norm[g].real - rx->Ry_slow[g].real);
        rx->Ry_slow[g].imag += (1.0f - WEAK_ALPHA) * (rx->Ry_norm[g].imag - rx->Ry_slow[g].imag);
        float mag = rade_cabs(rx->Ry_slow[g]);
        if (mag < weak_min) weak_min = mag;
        if (mag > rx->weak_all) rx->weak_all = mag;
        if (rx->state == RADE_RX_V2_SYNC && fabsf(g - rx->delta_hat) > WEAK_NEAR) continue;
        if (mag > rx->weak_max) { rx->weak_max = mag; rx->weak_g = g; }
    }
    float f = rx->state == RADE_RX_V2_SYNC ? rx->freq_offset : -atan2f(rx->Ry_slow[rx->weak_g].imag, rx->Ry_slow[rx->weak_g].real) * (float)RADE_FS / (2.0f * (float)M_PI * RADE_V2_M);
    frame_listen(rx, f);
    rx->both = rx->state == RADE_RX_V2_SYNC || (rx->weak_max > BOTH_CP && rx->frame_c > BOTH_F) ? rx->weak_max + BOTH_FRAME * rx->frame_c : 0.0f;
    rx->weak_n = (rx->state == RADE_RX_V2_IDLE && (rx->weak_max > WEAK_ON || rx->both > BOTH_ON) && rx->weak_max > TSIN * weak_min) ? rx->weak_n + 1 : 0;

    *sig_det  = (max_val > TSIG);
    *sine_det = (max_val / (min_val + 1e-12f) < TSIN);

    /* SNR estimate */
    float rho = max_val;
    if (rho >= 1.0f) rho = 1.0f - 1e-6f;
    if (rho <= 0.0f) rho = 1e-6f;
    float snr_raw = 10.0f * log10f(rho / (1.0f - rho)) - rx->snr_offset_dB;
    rx->snr_est_dB = rx->snr_corr_a * snr_raw + rx->snr_corr_b;
}

/*---------------------------------------------------------------------------*\
                       WRONG CARRIER DETECTOR
\*---------------------------------------------------------------------------*/

/* sum_n a[n] conj(b[n]), rotated by exp(j theta), double precision accumulation */
static void corr_rot(const RADE_COMP *a, const RADE_COMP *b, int n, double theta,
                     double *re, double *im) {
    double cr = 0.0, ci = 0.0;
    for (int k = 0; k < n; k++) {
        cr += (double)a[k].real * b[k].real + (double)a[k].imag * b[k].imag;
        ci += (double)a[k].imag * b[k].real - (double)a[k].real * b[k].imag;
    }
    double c = cos(theta), s = sin(theta);
    *re = cr * c - ci * s;
    *im = cr * s + ci * c;
}

/* Wrong carrier detector and mistune direction, time domain, no timing or DFT.
   Port of radae_v2.py _update_wrong_k().

   rho is the normalised autocorrelation of the received signal at a lag of one
   frame, 2(Ncp+M) samples, over the last WK_N symbols. The encoder output is
   smooth from frame to frame, so rho > 0 when the carriers are aligned. A freq
   error of k carriers (k*Fs/M Hz) rotates each carrier by 2 pi k Fs/M 2(Ncp+M)/Fs
   = 5 pi k per frame, so rho changes sign for k = +/-1 (k = +/-2 is not detected).

   Mistune direction: at lags 2(Ncp+M) +/- d (d inside the CP) each carrier adds a
   phase proportional to its frequency, so angle(R(+d) R(-d)*)/(2d) measures where
   the frame to frame correlated energy sits, ~360 Fs/M/Fs deg/sample per carrier
   of offset. Accumulated while acquisition is being vetoed. */
static void update_wrong_k(rade_rx_v2_state *rx) {
    const int    L   = RADE_V2_SYM_LEN;
    const int    N   = RADE_V2_WK_N;
    const int    D   = RADE_V2_DIR_D;
    const int    lag = 2 * L;
    const int    n0  = RADE_V2_WK_BUF_SIZE - N * L;
    const double Fs  = (double)RADE_FS;
    const RADE_COMP *y = rx->wk_buf;

    float f;
    if (rx->state == RADE_RX_V2_IDLE) {
        int dg = (int)rx->delta_hat_g;
        f = -atan2f(rx->Ry_smooth[dg].imag, rx->Ry_smooth[dg].real)
            * (float)RADE_FS / (2.0f * (float)M_PI * RADE_V2_M);
    } else {
        f = rx->freq_offset;
    }

    const RADE_COMP *a = &y[n0];
    const RADE_COMP *b = &y[n0 - lag];
    double c_re, c_im;
    corr_rot(a, b, N * L, -2.0 * M_PI * f * lag / Fs, &c_re, &c_im);
    double pa = 0.0, pb = 0.0;
    for (int k = 0; k < N * L; k++) {
        pa += (double)a[k].real * a[k].real + (double)a[k].imag * a[k].imag;
        pb += (double)b[k].real * b[k].real + (double)b[k].imag * b[k].imag;
    }
    double p = 0.5 * (pa + pb) + 1e-12;
    rx->rho     = (float)(c_re / p);
    rx->wrong_k = (rx->rho < WK_T);

    /* mistune direction, active for DIR_TIMEOUT symbols after a veto or in sync drop */
    if (!rx->wrong_k_en || rx->state != RADE_RX_V2_IDLE || rx->s - rx->dir_last > DIR_TIMEOUT) {
        rx->dir_Q.real = rx->dir_Q.imag = 0.0f;
        rx->dir_n   = 0;
        rx->mistune = 0;
        return;
    }
    double R_re[2], R_im[2];
    const int d_list[2] = {D, -D};
    for (int j = 0; j < 2; j++) {
        int d = d_list[j];
        double theta = -2.0 * M_PI * ((double)f * (lag + d) + (double)rx->fc * d) / Fs;
        corr_rot(a, &y[n0 - lag - d], N * L, theta, &R_re[j], &R_im[j]);
    }
    /* dir_Q += R(+d) conj(R(-d)) */
    rx->dir_Q.real += (float)(R_re[0] * R_re[1] + R_im[0] * R_im[1]);
    rx->dir_Q.imag += (float)(R_im[0] * R_re[1] - R_re[0] * R_im[1]);
    rx->dir_n++;
    rx->dir_slope = atan2f(rx->dir_Q.imag, rx->dir_Q.real) * 180.0f / (float)M_PI / (2.0f * D)
                    - rx->dir_bias;
    if (rx->dir_n >= DIR_NMIN && fabsf(rx->dir_slope) > DIR_T)
        rx->mistune = (rx->dir_slope > 0.0f) ? 1 : -1;
    else
        rx->mistune = 0;
}

int rade_rx_v2_mistune(const rade_rx_v2_state *rx) {
    return rx->mistune;
}

/*---------------------------------------------------------------------------*\
                              WIDE TUNING
\*---------------------------------------------------------------------------*/

#define CARRIER_HZ   ((float)RADE_FS / RADE_V2_M)
#define WIDE_IDLE    0.1f     /* smoothing per symbol of the same parity, idle */
#define WIDE_SYNC    0.02f    /* and in sync, in the long run */
#define WIDE_RHO     0.5f     /* weight of the frame to frame correlation, whose sign tells even from odd k */
#define WIDE_FULL    2.0f     /* weight of empty places among the 14 */
#define WIDE_HOME    0.05f    /* idle: preference for k = 0 */
#define WIDE_MARGIN  0.12f    /* sync: another place must be better by this */
#define WIDE_SETTLED 0.2f     /* and by this after WIDE_NEW symbols, when a wrong start would have shown */
#define WIDE_LEAN    0.1f     /* and the frame sync network must lean more there by this: a fade can empty the carriers at one side for seconds */
#define WIDE_SURE    500      /* the first so many symbols the place may still be a guess: */
#ifndef WIDE_START
#define WIDE_START   0.10f    /* then with this preference for k = 0, and the other rules for moving only after them */
#endif
#ifndef PART_ON
#define PART_ON      6.0f     /* the edge against the middle, power: search on a part of the band; a fade gives about 4 */
#endif
#define PART_OFF     (0.5f * PART_ON)
#ifndef PART_SURE
#define PART_SURE    0.25f    /* then the frame sync network must lean this much before a start */
#endif
#define PART_LOW     1012.0f
#define PART_LOW_TO  1620.0f
#define PART_HIGH    1250.0f
#define PART_HIGH_TO 1987.0f
#define SIDE_FROM    5.0f
#ifndef SIDE_HOME
#define SIDE_HOME    0.15f    /* with a strong neighbor, which fills carriers at one side: so much more preference for k = 0 */
#endif
#define WIDE_NEW     150
#ifndef NARROW
#define NARROW       0.42f    /* idle: share of the strongest carrier from which on not to start */
#ifndef NARROW_SURE
#define NARROW_SURE  0.3f     /* unless the frame sync network tells odd from even by this */
#endif
#endif

/* Frequency difference to the nearest whole carrier */
static float wrap_carrier(float f) { return f - CARRIER_HZ * roundf(f / CARRIER_HZ); }

float rade_rx_v2_freq_offset(const rade_rx_v2_state *rx) { return rx->freq_offset + CARRIER_HZ * rx->wide_k; }

/* Move to another place: BPF there, and what is in the buffers filtered again. */
static void wide_move(rade_rx_v2_state *rx, int k) {
    if (k == rx->wide_k) return;
    rx->wide_k = k;
    if (!rx->bpf_en) return;
    RADE_COMP y[RADE_V2_RAW_SIZE];
    rx->bpf.alpha     = 2.0f * (float)M_PI * (rx->bpf_centre + CARRIER_HZ * k) / (float)RADE_FS;
    rx->bpf.phase_inc = rade_cexp(-rx->bpf.alpha);
    rade_bpf_reset(&rx->bpf);
    for (int i = 0; i < RADE_V2_RAW_SIZE; i += RADE_V2_SYM_LEN)
        rade_bpf_process(&rx->bpf, &y[i], &rx->raw_buf[i], RADE_V2_SYM_LEN);
    for (int i = 0; i < RADE_V2_RX_BUF_SIZE; i++)
        rx->rx_buf[i] = rade_cscale(y[RADE_V2_RAW_SIZE - RADE_V2_RX_BUF_SIZE + i], rx->gain);
}

/* A strong neighbor beside the band: 0 none, 1 strong. All that comes in against what the BPF leaves; noise alone gives 4. Quick to come, slow to go: it is mostly speech. */
static void side_listen(rade_rx_v2_state *rx, const RADE_COMP *x, const RADE_COMP *y, int n) {
    float a = 0.0f, b = 0.0f, k = rx->notch_q ? 1.0f : 2.0f;
    for (int i = 0; i < n; i++) { a += rade_cabs2(x[i]); b += k * rade_cabs2(y[i]); }
    rx->side_all += 0.1f * (a - rx->side_all); rx->side_in += 0.1f * (b - rx->side_in);
    float v = (rx->side_all / (rx->side_in + 1e-20f) - SIDE_FROM) / SIDE_FROM; v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    rx->side = v > rx->side ? v : rx->side + 0.01f * (v - rx->side);
}

/* Somebody at one edge of the band spoils the search, which weighs all by power. When the four places at an edge tower over the middle one, search in the rest. */
static void part_listen(rade_rx_v2_state *rx, int nin) {
    enum { NS = RADE_V2_NC + 2 * RADE_V2_WIDE_K };
    float s[NS], lo = 0.0f, hi = 0.0f; int part = rx->part;
    for (int c = 0; c < NS; c++) { float v = rx->wide_p[c]; int i = c; for (; i > 0 && s[i - 1] > v; i--) s[i] = s[i - 1]; s[i] = v; }
    for (int c = 0; c < 4; c++) { lo += rx->wide_p[c] / 4; hi += rx->wide_p[NS - 1 - c] / 4; }
    float med = s[NS / 2] + 1e-20f; lo /= med; hi /= med;
    if (part == 0) part = hi > PART_ON && hi > lo ? -1 : lo > PART_ON ? 1 : 0;
    else if ((part < 0 ? hi : lo) < PART_OFF) part = 0;
    if (part && (part != rx->part || rx->part_k != rx->wide_k)) {            /* a new part: what is in the buffer once more */
        float a = part < 0 ? PART_LOW : PART_HIGH, b = part < 0 ? PART_LOW_TO : PART_HIGH_TO; RADE_COMP y[RADE_V2_RAW_SIZE];
        rade_bpf_init(&rx->bpf_part, RADE_BPF_NTAP, (float)RADE_FS, b - a, 0.5f * (a + b) + CARRIER_HZ * rx->wide_k, RADE_V2_SYM_LEN + RADE_BPF_NTAP);
        for (int i = 0; i < RADE_V2_RAW_SIZE; i += RADE_V2_SYM_LEN) rade_bpf_process(&rx->bpf_part, &y[i], &rx->raw_buf[i], RADE_V2_SYM_LEN);
        memcpy(rx->part_buf, &y[RADE_V2_RAW_SIZE - RADE_V2_RX_BUF_SIZE], sizeof rx->part_buf); rx->part_k = rx->wide_k;
    } else if (part) {
        RADE_COMP y[RADE_V2_SYM_LEN + TIMING_SHIFT]; rade_bpf_process(&rx->bpf_part, y, &rx->raw_buf[RADE_V2_RAW_SIZE - nin], nin);
        memmove(rx->part_buf, &rx->part_buf[nin], sizeof(RADE_COMP) * (RADE_V2_RX_BUF_SIZE - nin)); memcpy(&rx->part_buf[RADE_V2_RX_BUF_SIZE - nin], y, sizeof(RADE_COMP) * nin);
    }
    rx->part = part;
}

/* Run the frame sync network on every place, for the last two symbols. */
static void wide_listen(rade_rx_v2_state *rx) {
    enum { NS = RADE_V2_NC + 2 * RADE_V2_WIDE_K };
    int   dg = (int)(rx->state == RADE_RX_V2_IDLE ? rx->delta_hat_g : rx->delta_hat);
    float f  = rx->freq_offset;
    if (rx->state == RADE_RX_V2_IDLE) {
        float g = -atan2f(rx->Ry_smooth[dg].imag, rx->Ry_smooth[dg].real) * (float)RADE_FS / (2.0f * (float)M_PI * RADE_V2_M);
        f = rx->wide_f + wrap_carrier(g - rx->wide_f);
        int up = f > 36.0f ? 1 : f < -36.0f ? -1 : 0;        /* over the edge: the same frequency is now called differently */
        if (up) {
            float old[RADE_V2_WIDE_N][2];
            memcpy(old, rx->wide_m, sizeof(old));
            for (int k = 0; k < RADE_V2_WIDE_N; k++)
                for (int p = 0; p < 2; p++)
                    rx->wide_m[k][p] = (k - up >= 0 && k - up < RADE_V2_WIDE_N) ? old[k - up][p] : 0.5f;
            f -= up * CARRIER_HZ;
        }
        rx->wide_f = f;
    }

    /* 18 carriers of two symbols, from the input before the BPF, window as in the demodulator */
    RADE_COMP X[2][NS];
    int st = RADE_V2_RAW_SIZE - RADE_V2_RX_BUF_SIZE + RADE_V2_SYM_LEN + dg - RADE_V2_NCP + 16
             - (rx->bpf_en ? (RADE_BPF_NTAP - 1) / 2 : 0) - RADE_V2_SYM_LEN;
    for (int s = 0; s < 2; s++) {
        const RADE_COMP *y = &rx->raw_buf[st + s * RADE_V2_SYM_LEN];
        for (int c = 0; c < NS; c++) {
            float     w    = rx->ofdm.w[0] + 2.0f * (float)M_PI * (CARRIER_HZ * (c - RADE_V2_WIDE_K) + f) / (float)RADE_FS;
            RADE_COMP step = rade_cexp(-w), ph = rade_cone(), a = {0.0f, 0.0f};
            for (int n = 0; n < RADE_V2_M; n++) {
                a  = rade_cadd(a, rade_cmul(y[n], ph));
                ph = rade_cmul(ph, step);
            }
            X[s][c] = rade_cscale(a, rx->gain);
        }
    }
    float rate = WIDE_IDLE;
    if (rx->state != RADE_RX_V2_IDLE) {
        rate = 2.0f / (20.0f + rx->wide_n++);
        if (rate < WIDE_SYNC) rate = WIDE_SYNC;
    }
    /* A wrong place takes in positions that hold noise only. Strength over the median does not count: it may be another station. */
    float sorted[NS];
    for (int c = 0; c < NS; c++) {
        float v = 0.5f * (X[0][c].real * X[0][c].real + X[0][c].imag * X[0][c].imag + X[1][c].real * X[1][c].real + X[1][c].imag * X[1][c].imag);
        rx->wide_p[c] += 0.5f * rate * (v - rx->wide_p[c]);
        int i = c;
        for (; i > 0 && sorted[i - 1] > rx->wide_p[c]; i--) sorted[i] = sorted[i - 1];
        sorted[i] = rx->wide_p[c];
    }
    float med = sorted[NS / 2] + 1e-12f;
    for (int k = 0; k < RADE_V2_WIDE_N; k++) {
        float a = 0.0f;
        for (int c = 0; c < RADE_V2_NC; c++) a += log10f(fminf(rx->wide_p[k + c] / med, 1.0f) + 1e-3f);
        rx->wide_full[k] = a / RADE_V2_NC;
    }
    for (int k = 0; k < RADE_V2_WIDE_N; k++) {
        float z[RADE_V2_LATENT_DIM];
        for (int s = 0; s < 2; s++) {
            RADE_COMP turn = rade_cexp(-2.0f * (float)M_PI * (f + CARRIER_HZ * (k - RADE_V2_WIDE_K)) * RADE_V2_SYM_LEN * s / (float)RADE_FS);
            for (int c = 0; c < RADE_V2_NC; c++) {
                RADE_COMP v = rade_cmul(rade_cmul(X[s][c + k], turn), rx->ofdm.phase_corr[c]);
                z[2 * (s * RADE_V2_NC + c)]     = v.real;
                z[2 * (s * RADE_V2_NC + c) + 1] = v.imag;
            }
        }
        float *m = &rx->wide_m[k][rx->s % 2];
        *m += rate * (rade_frame_sync(&rx->sync_model, z, rx->arch) - *m);
    }
}

/* Carrier c at place k is where somebody else sits: does not count */
static int part_out(const rade_rx_v2_state *rx, int k, int c) { int i = c + k + RADE_V2_WIDE_K; return rx->part > 0 ? i < 4 : rx->part < 0 ? i >= RADE_V2_NC + 2 * RADE_V2_WIDE_K - 4 : 0; }

/* RADE fills all 14 carriers; Morse, teletype and the like fill one or two, and their prefix correlation can look like RADE's.
   Share of the power in the strongest carrier: a real signal starts below a third, also when it fades. */
static float narrow(const rade_rx_v2_state *rx, int k) {
    const float *p = &rx->wide_p[k + RADE_V2_WIDE_K];
    float top = 0.0f, sum = 1e-12f;
    for (int c = 0; c < RADE_V2_NC; c++) if (!part_out(rx, k, c)) { sum += p[c]; if (p[c] > top) top = p[c]; }
    return top / sum;
}

/* A weak start has little to go by. RADE fills its 14 carriers evenly, no carrier is like itself half a frame before (FT8 and other slow tones are),
   and the frame sync network leans to one order of the symbols. */
static int weak_sure(const rade_rx_v2_state *rx, int k) {
    const RADE_COMP *a = &rx->band_h[k + RADE_V2_WIDE_K]; const float *m = rx->wide_m[k + RADE_V2_WIDE_K], *q = &rx->band_p[k + RADE_V2_WIDE_K]; float s = 0, p = 1e-12f, m1 = 0, m2 = 0, f = rx->frame_k[k + RADE_V2_WIDE_K];
    int n = 0; for (int c = 0; c < RADE_V2_NC; c++) if (!part_out(rx, k, c)) { float x = rade_cabs2(a[c]); s += x; p += q[c]; n++; if (x > m1) { m2 = m1; m1 = x; } else if (x > m2) m2 = x; }
    p /= n;
    return rx->wide_full[k + RADE_V2_WIDE_K] > SURE_FULL && (s - m1 - m2) / (n - 2) / (p * p) < SURE_HALF * f * f && fabsf(m[0] - m[1]) > SURE_NET;
}

/* How well a place fits, k = -RADE_V2_WIDE_K..RADE_V2_WIDE_K */
static float wide_score(const rade_rx_v2_state *rx, int k) {
    const float *m = rx->wide_m[k + RADE_V2_WIDE_K];
    return (k == 0 ? SIDE_HOME * (rx->part ? 1.0f : rx->side) : 0.0f) + (rx->state == RADE_RX_V2_SYNC && k == 0 && rx->wide_n < WIDE_SURE ? WIDE_START : 0.0f) + (rx->weak_en && rx->state == RADE_RX_V2_IDLE && rx->Ry_max < TSIG ? BOTH_PLACE * rx->frame_k[k + RADE_V2_WIDE_K] : 0.0f) + fabsf(m[0] - m[1]) + (k % 2 ? -1.0f : 1.0f) * WIDE_RHO * rx->rho + WIDE_FULL * rx->wide_full[k + RADE_V2_WIDE_K];
}

static int wide_best(const rade_rx_v2_state *rx, int prefer, float by) {
    int best = prefer; float top = wide_score(rx, prefer) + by;
    for (int k = -RADE_V2_WIDE_K; k <= RADE_V2_WIDE_K; k++)
        if (wide_score(rx, k) > top) { best = k; top = wide_score(rx, k); }
    return best;
}

/*---------------------------------------------------------------------------*\
                           SYMBOL EXTRACTION
\*---------------------------------------------------------------------------*/

/* Freq-correct one symbol, shift it into rx_i[2*sym_len], save TD portion.
   Returns nothing; updates rx->rx_i, rx->rx_sym_td, rx->rx_phase. */
static void extract_symbol(rade_rx_v2_state *rx) {
    int sym_len = RADE_V2_SYM_LEN;
    int Ncp     = RADE_V2_NCP;

    int delta_hat_rx = (int)rx->delta_hat - Ncp;
    float omega = 2.0f * (float)M_PI * (rx->freq_offset + CARRIER_HZ * rx->wide_k) / (float)RADE_FS;

    /* Shift rx_i left by one symbol */
    memmove(rx->rx_i, &rx->rx_i[sym_len], sizeof(RADE_COMP) * sym_len);

    int st = sym_len + delta_hat_rx;
    rx->sym_back = RADE_V2_RX_BUF_SIZE - st + (rx->bpf_en ? (RADE_BPF_NTAP - 1) / 2 : 0);
    assert(st >= 0 && st + sym_len <= RADE_V2_RX_BUF_SIZE);

    /* Apply continuous phase rotation, store in rx_i[sym_len..] and rx_sym_td */
    for (int n = 0; n < sym_len; n++) {
        /* rx_phase *= exp(-j*omega) */
        RADE_COMP pstep;
        pstep.real =  cosf(-omega);
        pstep.imag =  sinf(-omega);
        rx->rx_phase = rade_cmul(rx->rx_phase, pstep);

        RADE_COMP samp = rx->rx_buf[st + n];
        rx->rx_i[sym_len + n] = rade_cmul(rx->rx_phase, samp);

        /* TD buffer (M samples after CP removal) */
        if (n >= Ncp)
            rx->rx_sym_td[n - Ncp] = rx->rx_i[sym_len + n];
    }

    /* Normalise phase magnitude to prevent drift */
    float pmag = sqrtf(rx->rx_phase.real * rx->rx_phase.real
                     + rx->rx_phase.imag * rx->rx_phase.imag);
    rx->rx_phase.real /= pmag;
    rx->rx_phase.imag /= pmag;
}

/*---------------------------------------------------------------------------*\
                           FRAME SYNC + DECODE
\*---------------------------------------------------------------------------*/

/* Whether the first and second symbol changed places at the last hop, seen some time after it */
static void hop_learn(rade_rx_v2_state *rx) {
    if (rx->hop_s && rx->s - rx->hop_s >= HOP_SEEN) {
        rx->hop_swap  = rx->hop_first != (rx->frame_sync_even > rx->frame_sync_odd);
        rx->hop_known = 1;
    }
}
static int hop_same(int a, int b) { int d = abs(a - b); return d < HOP_NEAR || d > RADE_V2_SYM_LEN - HOP_NEAR; }

/* Run FrameSyncNet, update even/odd accumulators.
   If the winning parity symbol, run the decoder and write features_out.
   Returns 1 if features_out was written. */
static int update_frame_sync_decode(rade_rx_v2_state *rx,
                                    float *features_out,
                                    int sig_det, int sine_det, int arch) {
    float metric = rade_frame_sync(&rx->sync_model, rx->az_hat, arch);

    int winning = 0;
    if (rx->s % 2) {
        rx->frame_sync_odd = BETA * rx->frame_sync_odd + (1.0f - BETA) * metric;
        winning = (rx->frame_sync_odd > rx->frame_sync_even);
    } else {
        rx->frame_sync_even = BETA * rx->frame_sync_even + (1.0f - BETA) * metric;
        winning = (rx->frame_sync_even > rx->frame_sync_odd);
    }

    if (!winning)
        return 0;

#ifdef RADE_NO_OPUS
    (void)features_out; (void)sig_det; (void)sine_det;
#else
    /* Decode latents -> features */
    int frames   = RADE_V2_FRAMES_PER_STEP;
    int num_feat = RADE_V2_NUM_FEATURES;       /* 21 including auxdata */
    int num_used = RADE_V2_NUM_USED_FEATURES;  /* 20 */
    int nb_total = RADE_V2_NB_TOTAL_FEATURES;  /* 36 */

    float dec_features[RADE_V2_FRAMES_PER_STEP * RADE_V2_NUM_FEATURES];
    rade_core_decoder_v2(&rx->dec_state, &rx->dec_model, dec_features, rx->az_hat, arch);

    memset(features_out, 0, sizeof(float) * RADE_V2_FEATURES_OUT);
    for (int f = 0; f < frames; f++) {
        float *dst = &features_out[f * nb_total];
        float *src = &dec_features[f * num_feat];
        if (src[18] < -1.4f) src[18] = -1.4f;   /* limit_pitch, matches radae_v2.py default */
        for (int j = 0; j < num_used; j++)
            dst[j] = src[j];
    }

    /* Store data symbol from first frame (soft decision ±1) */
    rx->data_symbol = dec_features[0 * num_feat + num_used];
#endif

    return 1;
}

float rade_rx_v2_get_data_symbol(const rade_rx_v2_state *rx) {
    return rx->data_symbol;
}

/*---------------------------------------------------------------------------*\
                           EOO DETECTION
\*---------------------------------------------------------------------------*/

/* Channel sparsity EOO metric, IIR-smooth, threshold. */
static int detect_eoo(rade_rx_v2_state *rx) {
    float metric = rade_v2_ofdm_eoo_metric(&rx->ofdm, rx->rx_sym_td);
    rx->eoo_smooth = ALPHA_EOO * rx->eoo_smooth + (1.0f - ALPHA_EOO) * metric;
    return (rx->eoo_smooth > TEOO);
}

/*---------------------------------------------------------------------------*\
                           TIMING ADJUSTMENT
\*---------------------------------------------------------------------------*/

/* Shift delta_hat and rotate Ry_smooth to keep timing centred. */
static int adjust_timing(rade_rx_v2_state *rx) {
    if (!rx->timing_adj)
        return RADE_V2_SYM_LEN;

    int sym_len = RADE_V2_SYM_LEN;
    int shift   = TIMING_SHIFT;
    int nin     = sym_len;

    if (rx->delta_hat > (float)(3 * sym_len / 4)) {
        rx->delta_hat -= (float)shift;
        /* Rotate Ry_smooth left by shift */
        RADE_COMP tmp[TIMING_SHIFT];
        memcpy(tmp, rx->Ry_smooth, sizeof(RADE_COMP) * shift);
        memmove(rx->Ry_smooth, &rx->Ry_smooth[shift], sizeof(RADE_COMP) * (sym_len - shift));
        memcpy(&rx->Ry_smooth[sym_len - shift], tmp, sizeof(RADE_COMP) * shift);
        memcpy(tmp, rx->Ry_slow, sizeof(RADE_COMP) * shift);
        memmove(rx->Ry_slow, &rx->Ry_slow[shift], sizeof(RADE_COMP) * (sym_len - shift));
        memcpy(&rx->Ry_slow[sym_len - shift], tmp, sizeof(RADE_COMP) * shift);
        nin = sym_len + shift;
    } else if (rx->delta_hat < (float)(sym_len / 4)) {
        rx->delta_hat += (float)shift;
        /* Rotate Ry_smooth right by shift */
        RADE_COMP tmp[TIMING_SHIFT];
        memcpy(tmp, &rx->Ry_smooth[sym_len - shift], sizeof(RADE_COMP) * shift);
        memmove(&rx->Ry_smooth[shift], rx->Ry_smooth, sizeof(RADE_COMP) * (sym_len - shift));
        memcpy(rx->Ry_smooth, tmp, sizeof(RADE_COMP) * shift);
        memcpy(tmp, &rx->Ry_slow[sym_len - shift], sizeof(RADE_COMP) * shift);
        memmove(&rx->Ry_slow[shift], rx->Ry_slow, sizeof(RADE_COMP) * (sym_len - shift));
        memcpy(rx->Ry_slow, tmp, sizeof(RADE_COMP) * shift);
        nin = sym_len - shift;
    }

    return nin;
}

/*---------------------------------------------------------------------------*\
                                  AGC
\*---------------------------------------------------------------------------*/

#define AGC_ALPHA 0.99875f  /* IIR filter coeff for AGC power estimate, tau~0.1s @ Fs=8000 */

/* Gain to bring rx_in's RMS to agc_target, clipped. Power
   estimate is a persistent per-sample IIR average (rx->agc_power) --
   matches radae_v2.py's _compute_gain(), but for the limit upward: 20 dB there, too little for audio below -40 dB. */
#define AGC_MAX 3000.0f
static float compute_gain(rade_rx_v2_state *rx, const RADE_COMP *rx_in, int nin) {
    if (!rx->agc_en)
        return 1.0f;

    float p = rx->agc_power;
    for (int i = 0; i < nin; i++) {
        float mag_sq = rx_in[i].real * rx_in[i].real + rx_in[i].imag * rx_in[i].imag;
        p = AGC_ALPHA * p + (1.0f - AGC_ALPHA) * mag_sq;
    }
    rx->agc_power = p;

    float gain = rx->agc_target / (sqrtf(p) + 1e-6f);
    if (gain < 0.1f) gain = 0.1f;
    if (gain > AGC_MAX) gain = AGC_MAX;
    return gain;
}

/*---------------------------------------------------------------------------*\
                           MAIN PROCESS FUNCTION
\*---------------------------------------------------------------------------*/

int rade_rx_v2_process(rade_rx_v2_state *rx, float *features_out,
                       const RADE_COMP *rx_in) {
    int sym_len  = RADE_V2_SYM_LEN;
    int buf_size = RADE_V2_RX_BUF_SIZE;
    int nin      = rx->nin;

    /* --- Non-finite input guard ---
       One NaN or Inf sample would get into the AGC, BPF and other IIR states
       and stop the receiver permanently.  As in Opus, test the block energy
       (NaN/Inf, or overflow from absurdly large samples) and replace a bad
       block with silence, which the receiver treats as a short dropout. */
    RADE_COMP rx_zeros[RADE_V2_SYM_LEN + TIMING_SHIFT];
    float energy = 0.0f;
    for (int i = 0; i < nin; i++)
        energy += rx_in[i].real * rx_in[i].real + rx_in[i].imag * rx_in[i].imag;
    if (is_nonfinite(energy)) {
        memset(rx_zeros, 0, sizeof(RADE_COMP) * nin);
        rx_in = rx_zeros;
        rx->n_nonfinite++;
    }

    /* --- Notch --- */
    RADE_COMP rx_notched[RADE_V2_SYM_LEN + TIMING_SHIFT];
    if (rx->notch_en) {
        for (int i = 0; i < nin && !rx->notch_q; i++)
            rx->notch_q = (rx_in[i].imag != 0.0f);
        for (int i = 0; i < nin; i++) {
            rx_notched[i].real = notch(&rx->notch[0], rx_in[i].real);
            rx_notched[i].imag = rx->notch_q ? notch(&rx->notch[1], rx_in[i].imag) : 0.0f;
        }
        rx_in = rx_notched;
    }

    memmove(rx->raw_buf, &rx->raw_buf[nin], sizeof(RADE_COMP) * (RADE_V2_RAW_SIZE - nin));
    memcpy(&rx->raw_buf[RADE_V2_RAW_SIZE - nin], rx_in, sizeof(RADE_COMP) * nin);

    /* --- BPF --- */
    RADE_COMP rx_filtered[RADE_V2_SYM_LEN + TIMING_SHIFT];
    const RADE_COMP *rx_samples = rx_in;
    if (rx->bpf_en) {
        rade_bpf_process(&rx->bpf, rx_filtered, rx_in, nin);
        side_listen(rx, rx_in, rx_filtered, nin);
        if (rx->wide_en) part_listen(rx, nin);
        rx_samples = rx_filtered;
    }

    /* --- AGC --- */
    RADE_COMP rx_scaled[RADE_V2_SYM_LEN + TIMING_SHIFT];
    float gain = compute_gain(rx, rx_samples, nin);
    rx->gain = gain;
    if (gain != 1.0f) {
        for (int i = 0; i < nin; i++) {
            rx_scaled[i].real = rx_samples[i].real * gain;
            rx_scaled[i].imag = rx_samples[i].imag * gain;
        }
        rx_samples = rx_scaled;
    }

    /* --- Shift rx_buf, append new samples --- */
    memmove(rx->rx_buf, &rx->rx_buf[nin], sizeof(RADE_COMP) * (buf_size - nin));
    memcpy(&rx->rx_buf[buf_size - nin], rx_samples, sizeof(RADE_COMP) * nin);
    memmove(rx->wk_buf, &rx->wk_buf[nin], sizeof(RADE_COMP) * (RADE_V2_WK_BUF_SIZE - nin));
    memcpy(&rx->wk_buf[RADE_V2_WK_BUF_SIZE - nin], rx_samples, sizeof(RADE_COMP) * nin);

    /* --- CP autocorrelation --- */
    compute_autocorr(rx);

    /* --- Signal detection --- */
    int sig_det, sine_det;
    detect_signal(rx, &sig_det, &sine_det);

    /* --- Wrong carrier detector --- */
    update_wrong_k(rx);

    /* --- Wide tuning --- */
    int wide_k = 0;
    if (rx->wide_en) {
        wide_listen(rx);
        if (rx->state == RADE_RX_V2_IDLE) {
            int back = rx->hop_en && rx->last_s && rx->s - rx->last_s < BACK_TIME && fabsf(wrap_carrier(rx->wide_f - rx->last_f)) < BACK_NEAR;
            if (back) {
                int k = rx->last_k + (int)roundf((rx->last_f - rx->wide_f) / CARRIER_HZ);
                wide_k = abs(k) <= RADE_V2_WIDE_K ? wide_best(rx, k, BACK_SURE) : wide_best(rx, 0, WIDE_HOME);
            } else
                wide_k = wide_best(rx, 0, rx->weak_en && !sig_det ? BOTH_HOME : WIDE_HOME);
        } else {
            wide_k = wide_best(rx, rx->wide_k, rx->wide_n < (WIDE_START > 0 ? WIDE_SURE : WIDE_NEW) ? WIDE_MARGIN : WIDE_SETTLED);
            if (wide_k != rx->wide_k && rx->wide_n >= WIDE_SURE) {
                const float *a = rx->wide_m[rx->wide_k + RADE_V2_WIDE_K], *b = rx->wide_m[wide_k + RADE_V2_WIDE_K];
                if (fabsf(b[0] - b[1]) < fabsf(a[0] - a[1]) + WIDE_LEAN) wide_k = rx->wide_k;
            }
            if (wide_k != rx->wide_k) {
                const float *m = rx->wide_m[wide_k + RADE_V2_WIDE_K];
                if (rx->verbose)
                    fprintf(stderr, "sync: moved from %+d to %+d carriers\n", rx->wide_k, wide_k);
                wide_move(rx, wide_k);
                rx->frame_sync_even = 0.05f * m[0];
                rx->frame_sync_odd  = 0.05f * m[1];
            }
        }
        if (wide_k % 2) rx->rho = -rx->rho;                  /* measured as if k were 0 */
        rx->wrong_k = (rx->rho < WK_T);
        rx->mistune = 0;
    }

    /* --- State machine --- */
    int valid_output = 0;
    int eoo_flag     = 0;
    int next_state   = rx->state;

    if (rx->state == RADE_RX_V2_IDLE) {
        /* Count consecutive sig_det and not sine_det symbols */
        if (sig_det && !sine_det)
            rx->count++;
        else
            rx->count = 0;

        /* A weak signal, seen only over a longer time */
        int weak = rx->weak_en && rx->count < 5 && rx->weak_n >= WEAK_RUN && !(rx->wrong_k_en && rx->wrong_k)
                   && (rx->weak_max > WEAK_ON || !rx->wide_en || weak_sure(rx, wide_k));
        if (weak) {
            rx->count       = 5;
            rx->delta_hat_g = rx->weak_g;
            memcpy(rx->Ry_smooth, rx->Ry_slow, sizeof(rx->Ry_smooth));
        }

        /* All in one carrier: not RADE, or RADE under another signal. Wait, unless odd and even symbols already look different. */
        if (rx->count == 5 && rx->wide_en && narrow(rx, wide_k) > NARROW
            && fabsf(rx->wide_m[wide_k + RADE_V2_WIDE_K][0] - rx->wide_m[wide_k + RADE_V2_WIDE_K][1]) < NARROW_SURE)
            rx->count = 4;

        /* Somebody at the edge, Morse perhaps: the network must hear RADE before a start */
        if (rx->count == 5 && rx->wide_en && rx->part
            && fabsf(rx->wide_m[wide_k + RADE_V2_WIDE_K][0] - rx->wide_m[wide_k + RADE_V2_WIDE_K][1]) < PART_SURE)
            rx->count = 4;

        /* Carriers off by one (freq offset outside +/-Fs/(2M)): don't sync. Reset
           Ry_smooth (like EOO) so it must build up again before the next attempt. */
        if (rx->count == 5 && rx->wrong_k_en && rx->wrong_k) {
            rx->count    = 0;
            rx->n_veto++;
            rx->dir_last = rx->s;
            memset(rx->Ry_smooth, 0, sizeof(rx->Ry_smooth));
            memset(rx->Ry_slow, 0, sizeof(rx->Ry_slow));
            if (rx->verbose)
                fprintf(stderr, "sync: acquisition vetoed (wrong carrier) n_veto=%d rho=%.2f\n",
                        rx->n_veto, rx->rho);
        }

        if (rx->count == 5) {
            /* Acquire: set initial timing/freq from argmax */
            int   dg            = (int)rx->delta_hat_g;
            float delta_phi     = atan2f(rx->Ry_smooth[dg].imag,
                                         rx->Ry_smooth[dg].real);
            rx->delta_hat       = rx->delta_hat_g;
            rx->delta_rate      = 0.0f;
            rx->freq_offset     = -delta_phi * (float)RADE_FS / (2.0f * (float)M_PI * RADE_V2_M);
            if (rx->wide_en) {
                rx->freq_offset = rx->wide_f;
                rx->wide_n      = 0;
                wide_move(rx, wide_k);
            }
            rx->count           = 0;
            rx->count1          = 0;
            rx->frame_sync_even = rx->hop_en && rx->wide_en ? HOP_KEEP * rx->wide_m[wide_k + RADE_V2_WIDE_K][0] : 0.0f;     /* heard while idle */
            rx->frame_sync_odd  = rx->hop_en && rx->wide_en ? HOP_KEEP * rx->wide_m[wide_k + RADE_V2_WIDE_K][1] : 0.0f;
            rx->eoo_smooth      = 0.0f;
            rx->rho_sync        = rx->rho;
            rx->n_acq++;
            rx->hop_s = rx->hop_known = 0;
            next_state = RADE_RX_V2_SYNC;

            if (rx->verbose)
                fprintf(stderr, "sync: acquired n_acq=%d delta_hat=%.0f freq_offset=%.2f Hz\n",
                        rx->n_acq, rx->delta_hat, rx->freq_offset);
        }

    } else { /* RADE_RX_V2_SYNC */

        /* Too weak to measure on the fast average: go by the slow one, and stay */
        int   held          = rx->weak_en && !sig_det && (rx->weak_max > WEAK_HOLD || rx->both > BOTH_HOLD);
        if (held) {
            rx->delta_hat_g = rx->weak_g;
            sig_det         = 1;
            sine_det        = 0;
        }

        /* IIR-track timing and frequency offset */
        int   dg            = (int)rx->delta_hat_g;
        const RADE_COMP *Ry = held ? rx->Ry_slow : rx->Ry_smooth;
        float delta_phi     = atan2f(Ry[dg].imag, Ry[dg].real);
        rx->freq_offset_g   = -delta_phi * (float)RADE_FS / (2.0f * (float)M_PI * RADE_V2_M);
        if (rx->timing_pi) {
            /* Proportional + integral (type 2) timing loop. delta_rate learns the
               sample clock drift, so a steady drift leaves no steady state lag.
               The one pole IIR below lags a drift by (drift/symbol)/(1-BETA).
               The integrator is frozen when no signal is detected, so it doesn't
               wander on noise during fades. */
            float delta_err = rx->delta_hat_g - rx->delta_hat;
            if (sig_det) {
                float rate_max = TIMING_RATE_MAX_PPM * 1E-6f * (float)RADE_V2_SYM_LEN;
                rx->delta_rate += TIMING_KI * delta_err;
                if (rx->delta_rate >  rate_max) rx->delta_rate =  rate_max;
                if (rx->delta_rate < -rate_max) rx->delta_rate = -rate_max;
            }
            rx->delta_hat += rx->delta_rate + TIMING_KP * delta_err;
        } else {
            rx->delta_hat = BETA * rx->delta_hat + (1.0f - BETA) * (float)rx->delta_hat_g;
        }
        rx->freq_offset    += (1.0f - FBETA) * wrap_carrier(rx->freq_offset_g - rx->freq_offset);   /* the prefix cannot tell whole carriers */

        /* Hangover counter */
        if (!sig_det || sine_det)
            rx->count++;
        else
            rx->count = 0;
        if (rx->count == rx->hangover) {
            next_state = RADE_RX_V2_IDLE;
            rx->count  = 0;
            rx->count1 = 0;
        }

        /* Re-acquire check: new signal with different timing or frequency */
        rx->new_sig_delta_hat = (fabsf((float)rx->delta_hat_g - rx->delta_hat) > (float)RADE_V2_NCP);
        rx->new_sig_f_hat     = (fabsf(wrap_carrier(rx->freq_offset_g - rx->freq_offset)) > 5.0f);
        if (sig_det && !held && (rx->new_sig_delta_hat || rx->new_sig_f_hat))
            rx->count1++;
        else
            rx->count1 = 0;
        if (rx->count1 == 5 && rx->hop_en && !rx->new_sig_f_hat) {
            float d = (float)rx->delta_hat_g - rx->delta_hat, e = rx->frame_sync_even, o = rx->frame_sync_odd, m = e > o ? e : o;
            if (rx->verbose)
                fprintf(stderr, "sync: hop of %.0f samples to another path\n", d);
            rx->delta_hat = rx->delta_hat_g;
            m = m > HOP_KEEP ? HOP_KEEP / m : 1.0f;
            int swap = fabsf(d) > RADE_V2_SYM_LEN / 2;              /* nearer the other way around: the symbol before or after */
            int by   = ((int)lrintf(d) + RADE_V2_SYM_LEN) % RADE_V2_SYM_LEN;
            hop_learn(rx);
            if (rx->hop_known && (hop_same(by, rx->hop_by) || hop_same(by, RADE_V2_SYM_LEN - rx->hop_by)))
                swap = rx->hop_swap;                                /* the same two paths as before: what it turned out to be then */
            else {
                rx->hop_known = 0;
                rx->hop_by    = by;
            }
            rx->hop_first = e > o;
            rx->hop_s     = rx->s;
            rx->frame_sync_even = m * (swap ? o : e);
            rx->frame_sync_odd  = m * (swap ? e : o);
            rx->count1 = 0;
        } else if (rx->count1 == 5) {
            next_state = RADE_RX_V2_IDLE;
            rx->count  = 0;
            rx->count1 = 0;
        }

        /* Started on nothing, or on something else: a weak signal shows at another timing */
        rx->else_n = held && rx->weak_all > rx->weak_max + BOTH_ELSE ? rx->else_n + 1 : 0;
        const float *lean = rx->wide_m[rx->wide_k + RADE_V2_WIDE_K];
        rx->lean_n = held && rx->wide_en && rx->wide_n > LEAN_NEW && fabsf(lean[0] - lean[1]) < LEAN ? rx->lean_n + 1 : 0;
        if (rx->else_n == WEAK_RUN || rx->lean_n == LEAN_RUN) {
            next_state = RADE_RX_V2_IDLE;
            rx->count = rx->count1 = rx->else_n = rx->lean_n = 0;
        }

        /* A wrong carrier sync that got past the idle veto (e.g. an interfering tone
           corrupted the freq estimate) gives a sustained -ve rho: drop back to idle */
        if (rx->wrong_k_en) {
            rx->rho_sync = WK_SYNC_ALPHA * rx->rho_sync + (1.0f - WK_SYNC_ALPHA) * rx->rho;
            if (rx->rho_sync < WK_SYNC_T) {
                next_state   = RADE_RX_V2_IDLE;
                rx->count    = 0;
                rx->count1   = 0;
                rx->n_wk_drop++;
                rx->rho_sync = 0.0f;
                rx->dir_last = rx->s;
                memset(rx->Ry_smooth, 0, sizeof(rx->Ry_smooth));
                memset(rx->Ry_slow, 0, sizeof(rx->Ry_slow));
                if (rx->verbose)
                    fprintf(stderr, "sync: dropped (wrong carrier) n_wk_drop=%d\n", rx->n_wk_drop);
            }
        }

        /* Extract freq-corrected symbol */
        extract_symbol(rx);

        /* OFDM demodulate -> az_hat */
        int time_offset = -16;
        rade_v2_ofdm_demod_frame(&rx->ofdm, rx->az_hat, rx->rx_i, time_offset);

        /* EOO detection */
        if (detect_eoo(rx)) {
            if (rx->verbose)
                fprintf(stderr, "sync: EOO detected\n");
            rx->count      = 0;
            rx->count1     = 0;
            rx->eoo_smooth = 0.0f;
            /* Zero Ry_smooth to prevent instant re-sync */
            memset(rx->Ry_smooth, 0, sizeof(rx->Ry_smooth));
            memset(rx->Ry_slow, 0, sizeof(rx->Ry_slow));
            next_state = RADE_RX_V2_IDLE;
            eoo_flag   = 1;
        } else {
            /* Frame sync + decode */
            valid_output = update_frame_sync_decode(rx, features_out, sig_det, sine_det, rx->arch);
            if (valid_output)
                rx->i++;
        }

        /* Timing adjustment */
        rx->nin = adjust_timing(rx);
    }

    if (rx->state == RADE_RX_V2_SYNC && rx->wide_n > WIDE_NEW) {
        rx->last_s = rx->s;
        rx->last_f = rx->freq_offset;
        rx->last_k = rx->wide_k;
    }

    /* Symbol counter always advances */
    rx->s++;

    /* Print verbose status */
    if (rx->verbose >= 3) {
        fprintf(stderr, "%4d %4d %s nin: %3d "
                "sig: %d sine: %d c: %2d nsd: %d nsf: %d c1: %2d "
                "fs: %d delta_hat: %3.0f g: %3.0f f_off: %5.2f f_off_g: %5.2f "
                "Ry_max: %5.2f snr: %5.1f dB rho: %5.2f mistune: %2d eoo: %.3f\n",
                rx->s, rx->i,
                (rx->state == RADE_RX_V2_IDLE) ? "idle" : "sync",
                rx->nin, sig_det, sine_det,
                rx->count, rx->new_sig_delta_hat, rx->new_sig_f_hat, rx->count1,
                (rx->frame_sync_odd > rx->frame_sync_even),
                rx->delta_hat, rx->delta_hat_g,
                rx->freq_offset, rx->freq_offset_g,
                rx->Ry_max, rx->snr_est_dB, rx->rho, rx->mistune, rx->eoo_smooth);
    } else if (rx->verbose >= 2) {
        fprintf(stderr, "%4d %4d %s sig: %d f_off: %5.2f snr: %5.1f dB eoo: %.3f mistune: %2d\n",
                rx->s, rx->i,
                (rx->state == RADE_RX_V2_IDLE) ? "idle" : "sync",
                sig_det, rx->freq_offset, rx->snr_est_dB, rx->eoo_smooth, rx->mistune);
    }

    rx->state = next_state;

    /* Reset nin to sym_len when idle */
    if (rx->state == RADE_RX_V2_IDLE) {
        rx->nin = sym_len;
        if (rx->wide_k) {
            wide_move(rx, 0);
            memset(rx->wide_m, 0, sizeof(rx->wide_m));
        }
    }

    return (valid_output ? 0x1 : 0) | (eoo_flag ? 0x2 : 0);
}

float rade_rx_v2_clock_offset_ppm(const rade_rx_v2_state *rx) {
    if (!rx->timing_pi)
        return 0.0f;
    return rx->delta_rate * 1E6f / (float)RADE_V2_SYM_LEN;
}
