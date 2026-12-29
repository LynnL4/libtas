// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <errno.h>

int tas_vad_process(struct tas_vad *s, const int16_t *in, size_t count,
                    unsigned frame_ms, int threshold, int hangover_ms)
{
    if (!s || !in || !count || count > TAS_MAX_SAMPLES * TAS_MAX_CHANNELS || !frame_ms || frame_ms > TAS_MAX_FRAME_MS ||
        threshold < 1 || threshold > 32768 || hangover_ms < 0 || hangover_ms > 65535)
        return -EINVAL;
    uint64_t energy = 0;
    int32_t peak = 0;
    for (size_t i = 0; i < count; ++i) {
        int32_t x = in[i];
        energy += x*x;
        if (x < 0) x = -x;
        if (x > peak) peak = x;
    }
    s->peak = peak;
    s->mean_square = energy / count;
    if (s->mean_square >= (uint32_t)threshold * threshold) {
        s->active = true;
        s->remaining_ms = hangover_ms;
    } else {
        s->active = s->remaining_ms > 0;
        s->remaining_ms = s->remaining_ms > frame_ms ? s->remaining_ms - frame_ms : 0;
    }
    return 0;
}
