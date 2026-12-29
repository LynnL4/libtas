// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>

/* For a closely spaced pair, use 5 ms of the frame. Products fit in 32
 * bits, but summing 78 full-scale products needs a wider accumulator. */
static int delay(const int16_t *in)
{
    int64_t early = 0, center = 0, late = 0;
    for (int i = 1; i < 79; ++i) {
        int32_t left = in[2*i];
        early  += left * in[2*i - 1];
        center += left * in[2*i + 1];
        late   += left * in[2*i + 3];
    }
    if (late > center && late > early) return 1;
    if (early > center && early > late) return -1;
    return 0;
}

int tas_mic_merge(const int16_t *in, int16_t *out, bool align)
{
    int lag = align ? delay(in) : 0;
    for (int i = 0; i < TAS_DSP_SAMPLES; ++i) {
        int r = i + lag;
        if (r < 0 || r >= TAS_DSP_SAMPLES) r = i;
        out[i] = ((int32_t)in[2*i] + in[2*r + 1]) / 2;
    }
    return lag;
}
