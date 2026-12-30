/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
/* Receiver for RADE V2 with our own decoder: 8 kHz audio in, 16 kHz speech out. Plain C and libm. */
#ifndef RX2_H
#define RX2_H

#define RX2_IN_MAX  200       /* samples a call can ask for */
#define RX2_OUT_MAX 2560      /* samples a call can give */
#define RX2_DELAY   1600      /* speech samples the decoder looks ahead: 100 ms */

typedef struct rx2 rx2;

rx2  *rx2_open(const char *weights);                          /* NULL when the file is missing or not ours */
void  rx2_close(rx2 *r);
int   rx2_nin(const rx2 *r);                                  /* samples the next call takes: 120, 160 or 200 */
int   rx2_process(rx2 *r, const float *in, float *out);       /* takes rx2_nin() samples, returns how many it gave: 640 for a frame, more at the end of an over, 0 without a signal and also in many calls while receiving, so ask rx2_sync whether there is one */
int   rx2_sync(const rx2 *r);                                 /* 1: receiving */
float rx2_snr(const rx2 *r);                                  /* dB in 3 kHz, RADE's estimate, to show only: up to 4 dB high on steady signals, far too low with strong echoes */
float rx2_text(const rx2 *r);                                 /* the text bit of the frame just given, soft, about +1 or -1, as RADE's rade_rx_get_data_symbol; take it once after every call that gave 640 or more */
float rx2_tuning(const rx2 *r);                               /* Hz the signal is off */
long  rx2_start(const rx2 *r);                                /* input sample where the frame just given began */

#endif
