// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>

#include <errno.h>
#define UNITY 65536

int tas_agc_init(struct tas_agc *s, int target, int gate, int max_gain_q8)
{
    if (!s || target < 1 || target > INT16_MAX || gate < 0 || gate >= target ||
        max_gain_q8 < 256 || max_gain_q8 > 4096) return -EINVAL;
    *s = (struct tas_agc){
        .target = target, .gate = gate, .max_gain_q8 = max_gain_q8,
        .gain_q16 = UNITY,
    };
    return 0;
}

static int32_t next_gain(struct tas_agc *s, int32_t peak)
{
    int32_t env = s->envelope;
    if (peak > env) {
        env += (3 * (peak - env) + 3) / 4;
    } else {
        env -= (env + 15) / 16;
        if (env < peak) env = peak;
    }
    s->envelope = env;
    int32_t target = UNITY;
    if (env > s->gate) {
        target = (int32_t)s->target * UNITY / env;
        int32_t ceiling = (int32_t)s->max_gain_q8 * 256;
        if (target > ceiling) target = ceiling;
        if (target < UNITY / 4) target = UNITY / 4;
    }
    /* Reduce gain faster than it recovers. Round toward the target to
     * avoid getting stuck a few steps short at low signal levels. */
    int32_t delta = target - s->gain_q16;
    return s->gain_q16 + (delta < 0 ? (delta - 3) / 4 : (delta + 255) / 256);
}

void tas_agc_process(struct tas_agc *s, const int16_t *in, int16_t *out)
{
    int32_t peak = 0;
    for (int i = 0; i < TAS_DSP_SAMPLES; ++i) {
        int32_t x = in[i];
        if (x < 0) x = -x;
        if (x > peak) peak = x;
    }
    /* Bound the ramp at both ends so a sudden peak cannot clip before
     * the following PCM16 node. Preserve unity even for -32768. */
    int32_t ceiling = peak > 0 ? INT16_MAX * 256 / peak : 4096;
    if (ceiling < 256) ceiling = 256;
    int32_t gain = next_gain(s, peak);
    if (gain > ceiling * 256) gain = ceiling * 256;
    int32_t start = s->gain_q16;
    if (start > ceiling * 256) start = ceiling * 256;
    int32_t ramp = start * TAS_DSP_SAMPLES;
    for (int i = 0; i < TAS_DSP_SAMPLES; ++i) {
        ramp += gain - start;
        int32_t q8 = (ramp / TAS_DSP_SAMPLES + 128) / 256;
        out[i] = ((int32_t)in[i] * q8) / 256;
    }
    s->gain_q16 = gain;
}
