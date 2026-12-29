// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>

/* Unit slope at the knee, asymptotic ceiling at 31000. */
void tas_limiter_process(const int16_t *in, int16_t *out, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        int32_t x = in[i];
        int32_t magnitude = x < 0 ? -x : x;
        if (magnitude > 26000)
            magnitude = 31000 - 25000000 / (magnitude - 26000 + 5000);
        out[i] = (int16_t)(x < 0 ? -magnitude : magnitude);
    }
}
