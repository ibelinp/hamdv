/* Copyright (c) 2026 Pieter Ibelings, N4IP. SPDX-License-Identifier: BSD-2-Clause */
/* The new decoder: received cells of RADE V2 to 16 kHz speech. Plain C, one thread, no libraries. */
#ifndef VOICE_H
#define VOICE_H

#define VO_NIN   122      /* values per frame of 40 ms: two symbols of 2 x 28 cells and 5 quality values */
#define VO_OUT   640      /* samples per frame */
#define VO_SYNCW (56 * 64 + 64 + 64 * 64 + 64 + 64 + 1)      /* weights of RADE's frame sync network, in the same file */

typedef struct voice voice;

voice *voice_open(const char *weights);                      /* NULL when the file is missing or not ours */
void   voice_close(voice *v);
void   voice_reset(voice *v);                                /* before every over */
void   voice_restart(voice *v);                              /* the same, but the last sound fades out under what comes */
void   voice_frame(voice *v, const float in[VO_NIN], float out[VO_OUT]);
void   voice_noise(voice *v, int on);                        /* 0: no random phases, only for comparing with the reference */
const float *voice_sync_weights(const voice *v);
const float *voice_text_weights(const voice *v);             /* of text.h, in the same file too; NULL in files without them */

#endif
