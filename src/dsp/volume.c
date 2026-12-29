// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <errno.h>

int tas_volume_process(const int16_t *in, int16_t *out, size_t frames,
                       unsigned channels, int from_q8, int to_q8)
{
    if (!in || !out || frames < 1 || frames > TAS_MAX_SAMPLES || channels < 1 || channels > TAS_MAX_CHANNELS ||
        from_q8 < 0 || from_q8 > 4096 || to_q8 < 0 || to_q8 > 4096) return -EINVAL;
    int32_t gain = from_q8 * 65536;
    int32_t step = (to_q8 - from_q8) * 65536 / (int32_t)frames;
    for (size_t i = 0; i < frames; ++i) {
        gain += step;
        int32_t q8 = (gain + 32768) / 65536;
        for (unsigned c = 0; c < channels; ++c) {
            int32_t x = (*in++ * q8) / 256;
            *out++ = x > INT16_MAX ? INT16_MAX : x < INT16_MIN ? INT16_MIN : (int16_t)x;
        }
    }
    return 0;
}
