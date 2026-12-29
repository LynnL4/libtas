// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_DSP_H
#define TAS_DSP_H
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Allocation-free PCM16 kernels. One 20 ms frame at 16 kHz per call.
 * Input and output may coincide. Otherwise they must be disjoint.
 * Mono arrays have 320 elements, stereo arrays 640 interleaved L/R.
 * Use separate state per stream. */
enum { TAS_DSP_RATE = 16000, TAS_DSP_SAMPLES = 320 };

/* Returns the estimated lag in samples (-1, 0, +1). Positive means R is late. */
int tas_mic_merge(const int16_t *stereo, int16_t *mono, bool align);

/* Zero-initialize to start or reset the DC blocker. */
struct tas_highpass { int32_t dc_q12; };
void tas_highpass_process(struct tas_highpass *s, const int16_t *in, int16_t *out);

struct tas_agc {
    int32_t envelope, gain_q16;
    uint16_t target, gate, max_gain_q8;
};
/* Initialize or reset. 0 <= gate < target <= 32767 in PCM peak units.
 * max_gain_q8 ranges from 256 (unity) to 4096 (16x). */
int tas_agc_init(struct tas_agc *s, int target, int gate, int max_gain_q8);
void tas_agc_process(struct tas_agc *s, const int16_t *in, int16_t *out);

/* Soft knee at 26000 PCM units. No state. */
void tas_limiter_process(const int16_t *in, int16_t *out);

#ifdef __cplusplus
}
#endif
#endif
