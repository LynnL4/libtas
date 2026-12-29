// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <errno.h>

int tas_highpass_init(struct tas_highpass *s, int rate, int cutoff_hz)
{
    if (!s || rate < TAS_MIN_RATE || rate > TAS_MAX_RATE || cutoff_hz < 1 ||
        cutoff_hz > rate/4) return -EINVAL;
    /* alpha = 2*pi*fc / (fs + 2*pi*fc), pi approximated by 355/113. */
    int32_t w = 710 * cutoff_hz, denominator = 113 * rate + w;
    int32_t alpha = ((int64_t)4096 * w + denominator/2) / denominator;
    *s = (struct tas_highpass){ .alpha_q12 = alpha ? alpha : 1 };
    return 0;
}

void tas_highpass_process(struct tas_highpass *s, const int16_t *in, int16_t *out,
                          size_t frames, unsigned channels)
{
    if (channels < 1 || channels > TAS_MAX_CHANNELS) return;
    for (size_t i = 0; i < frames; ++i) {
        for (unsigned c = 0; c < channels; ++c) {
            int32_t x = *in++ - s[c].dc_q12 / 4096;
            s[c].dc_q12 += x * s[c].alpha_q12;
            *out++ = x > INT16_MAX ? INT16_MAX : x < INT16_MIN ? INT16_MIN : (int16_t)x;
        }
    }
}
