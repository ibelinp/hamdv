/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
/* The text bit of RADE V2, one per frame of 40 ms: FreeDV sends the callsign on it. Read by RADE's own decoder network (David Rowe, BSD 2-Clause, weights unchanged), of which only the output for the bit is kept. */
#ifndef TEXT_H
#define TEXT_H

#define TX_W1 128
#define TX_W2 32
#define TX_IN 56
#define TX_WIDE (6 * TX_W1 + 5 * TX_W2)                       /* everything the layers have made, side by side */
#define TX_NW 1384385                                          /* values in the weights file */

typedef struct { const float *w; float h[5][TX_W1], past[5][TX_WIDE]; } text;

void  text_init(text *t, const float *w);
float text_frame(text *t, const float cells[TX_IN]);           /* 28 cells of a frame to the bit, soft: about +1 or -1 */

#endif
