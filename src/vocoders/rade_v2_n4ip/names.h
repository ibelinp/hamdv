/*=========================================================================
 * Name:            names.h
 * Purpose:         Gives this receiver's functions names of their own.
 *                  FreeDV also contains RADE's library, the origin of
 *                  rx/src, which has functions of the same names.
 *                  libsndfile has an rx2_open() too.
 *
 *                  Included ahead of every file here (see ../CMakeLists.txt),
 *                  so that they can stay as they came, and ahead of rx2.h
 *                  wherever that's used. A function that's
 *                  missing below shows up as defined twice when linking.
 *
 * License:         BSD 2-clause, as the rest of FreeDV.
 *=======================================================================*/

#ifndef RADE_V2_N4IP__NAMES_H
#define RADE_V2_N4IP__NAMES_H

#define rade_barker_pilots n4ip_rade_barker_pilots
#define rade_bpf_init n4ip_rade_bpf_init
#define rade_bpf_process n4ip_rade_bpf_process
#define rade_bpf_reset n4ip_rade_bpf_reset
#define rade_cdot n4ip_rade_cdot
#define rade_cmvmul n4ip_rade_cmvmul
#define rade_cmvmul_real n4ip_rade_cmvmul_real
#define rade_eoo_pilots n4ip_rade_eoo_pilots
#define rade_frame_sync n4ip_rade_frame_sync
#define rade_rx_v2_clock_offset_ppm n4ip_rade_rx_v2_clock_offset_ppm
#define rade_rx_v2_freq_offset n4ip_rade_rx_v2_freq_offset
#define rade_rx_v2_get_data_symbol n4ip_rade_rx_v2_get_data_symbol
#define rade_rx_v2_init n4ip_rade_rx_v2_init
#define rade_rx_v2_mistune n4ip_rade_rx_v2_mistune
#define rade_rx_v2_n_features_out n4ip_rade_rx_v2_n_features_out
#define rade_rx_v2_nin n4ip_rade_rx_v2_nin
#define rade_rx_v2_nin_max n4ip_rade_rx_v2_nin_max
#define rade_rx_v2_process n4ip_rade_rx_v2_process
#define rade_v2_ofdm_demod_frame n4ip_rade_v2_ofdm_demod_frame
#define rade_v2_ofdm_eoo_metric n4ip_rade_v2_ofdm_eoo_metric
#define rade_v2_ofdm_get_eoo n4ip_rade_v2_ofdm_get_eoo
#define rade_v2_ofdm_init n4ip_rade_v2_ofdm_init
#define rade_v2_ofdm_mod_frame n4ip_rade_v2_ofdm_mod_frame
#define rx2_close n4ip_rx2_close
#define rx2_nin n4ip_rx2_nin
#define rx2_open n4ip_rx2_open
#define rx2_process n4ip_rx2_process
#define rx2_snr n4ip_rx2_snr
#define rx2_start n4ip_rx2_start
#define rx2_sync n4ip_rx2_sync
#define rx2_text n4ip_rx2_text
#define rx2_tuning n4ip_rx2_tuning
#define text_frame n4ip_text_frame
#define text_init n4ip_text_init
#define voice_close n4ip_voice_close
#define voice_frame n4ip_voice_frame
#define voice_noise n4ip_voice_noise
#define voice_open n4ip_voice_open
#define voice_reset n4ip_voice_reset
#define voice_restart n4ip_voice_restart
#define voice_sync_weights n4ip_voice_sync_weights
#define voice_text_weights n4ip_voice_text_weights

#endif /* RADE_V2_N4IP__NAMES_H */
