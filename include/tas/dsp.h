// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_DSP_H
#define TAS_DSP_H
#include <tas/config.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Allocation-free, interleaved PCM16. frames counts samples per channel.
 * Use 1..TAS_MAX_CHANNELS channels and blocks up to TAS_MAX_FRAME_MS.
 * Use identical or disjoint buffers with storage for the full output.
 * Keep one initialized state per stream. */
enum { TAS_MIX_ONE = 16384, TAS_REMIX_MAX_LAG = 8 };

/* Row-major Q14 matrix [output][input]. NULL averages all inputs to mono,
 * duplicates mono to all outputs or passes identical layouts through. */
int tas_remix(const int16_t *in, int16_t *out, size_t frames, unsigned inputs,
              unsigned outputs, const int16_t *matrix_q14);

/* Optional time-aligned stereo to mono downmix. Zero-initialize before the first frame.
 * A positive lag means the right channel is late. */
struct tas_remix_state {
    int16_t history[TAS_REMIX_MAX_LAG][2];
    int8_t lag;
    uint8_t pos;
};
int tas_remix_aligned(struct tas_remix_state *s, const int16_t *in, int16_t *out,
                      size_t frames, int max_lag, const int16_t *matrix_q14);

/* Allocate and initialize one tas_highpass per channel. */
struct tas_highpass { int32_t dc_q12, alpha_q12; };
int tas_highpass_init(struct tas_highpass *s, int rate, int cutoff_hz);
void tas_highpass_process(struct tas_highpass *s, const int16_t *in, int16_t *out,
                          size_t frames, unsigned channels);

struct tas_agc {
    int32_t envelope, gain_q16;
    uint16_t target, gate, max_gain_q8;
};
/* 0 <= gate < target <= 32767 in PCM peak units. Q8 gain 256..4096.
 * Gain is linked across channels to preserve the stereo image. */
int tas_agc_init(struct tas_agc *s, int target, int gate, int max_gain_q8);
void tas_agc_process(struct tas_agc *s, const int16_t *in, int16_t *out,
                     size_t frames, unsigned channels, unsigned frame_ms);

/* Soft knee at 26000. Count includes all channels. */
void tas_limiter_process(const int16_t *in, int16_t *out, size_t count);

/* Ramp from previous to new Q8 gain (0..4096) within a frame. */
int tas_volume_process(const int16_t *in, int16_t *out, size_t frames,
                       unsigned channels, int from_q8, int to_q8);

/* Zero-initialize per stream. Simple energy detector with a fixed RMS
 * threshold and hangover. Loud non-speech sounds may also trigger it. */
struct tas_vad {
    uint32_t mean_square;
    uint16_t peak, remaining_ms;
    bool active;
};
int tas_vad_process(struct tas_vad *s, const int16_t *in, size_t count,
                    unsigned frame_ms, int threshold, int hangover_ms);
#ifdef __cplusplus
}
#endif
#endif
