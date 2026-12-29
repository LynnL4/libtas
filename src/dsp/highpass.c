// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>

static int16_t saturate(int32_t x)
{
    return x > INT16_MAX ? INT16_MAX : x < INT16_MIN ? INT16_MIN : (int16_t)x;
}

void tas_highpass_process(struct tas_highpass *s, const int16_t *in, int16_t *out)
{
    for (int i = 0; i < TAS_DSP_SAMPLES; ++i) {
        int32_t sample = in[i] - s->dc_q12 / 4096;
        s->dc_q12 += sample * 156; /* Q12, 39/1024 */
        out[i] = saturate(sample);
    }
}
