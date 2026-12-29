// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <errno.h>
#include <string.h>

static int16_t mix(const int16_t *input, const int16_t *row, unsigned channels)
{
    int64_t sum = 0;
    for (unsigned c = 0; c < channels; ++c)
        sum += (int32_t)input[c] * row[c];
    sum /= TAS_MIX_ONE;
    return sum > INT16_MAX ? INT16_MAX : sum < INT16_MIN ? INT16_MIN : (int16_t)sum;
}

int tas_remix(const int16_t *in, int16_t *out, size_t frames, unsigned inputs,
              unsigned outputs, const int16_t *matrix)
{
    if (!in || !out || !inputs || inputs > TAS_MAX_CHANNELS ||
        !outputs || outputs > TAS_MAX_CHANNELS || frames > TAS_MAX_SAMPLES)
        return -EINVAL;
    if (!matrix) {
        if (inputs == outputs) {
            if (in != out) memcpy(out, in, frames * inputs * sizeof(*out));
        } else if (outputs == 1) {
            for (size_t i = 0; i < frames; ++i) {
                int32_t sum = 0;
                for (unsigned c = 0; c < inputs; ++c) sum += in[i*inputs+c];
                out[i] = sum / (int32_t)inputs;
            }
        } else if (inputs == 1) {
            for (size_t i = frames; i-- > 0;) {
                int16_t x = in[i];
                for (unsigned c = 0; c < outputs; ++c) out[i*outputs+c] = x;
            }
        } else return -EINVAL; /* No implied speaker layout. */
        return 0;
    }
    /* Expand backwards, compact forwards. Cache one sample per input
     * before writing any output, including for permutations in place. */
    int16_t sample[TAS_MAX_CHANNELS];
    for (size_t k = 0; k < frames; ++k) {
        size_t i = outputs > inputs ? frames - k - 1 : k;
        const int16_t *src = in + i*inputs;
        if (in == out) {
            memcpy(sample, src, inputs * sizeof(*src));
            src = sample;
        }
        for (unsigned c = 0; c < outputs; ++c)
            out[i*outputs+c] = mix(src, matrix + c*inputs, inputs);
    }
    return 0;
}

#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_REMIX_ALIGN)
/* Score a candidate with twice the covariance divided by total variance.
 * Scale PCM to keep all per-sample products and sums in 32 bits at 48 kHz.
 * Centering cancels DC offsets. Quiet or unrelated channels retain the lag. */
static int score(const int16_t *in, int n, int radius, int lag)
{
    int32_t sx = 0, sy = 0, xy = 0, energy = 0;
    int stride = (n + 2879) / 2880;
    int count = 0;
    for (int i = radius; i < n - radius; i += stride) {
        ++count;
        int32_t x = in[2*i] / 64, y = in[2*(i+lag)+1] / 64;
        sx += x;
        sy += y;
        xy += x*y;
        energy += x*x + y*y;
    }
    if (!count) return 0;
    xy -= ((int64_t)sx * sy) / count;
    energy -= ((int64_t)sx * sx + (int64_t)sy * sy) / count;
    if (energy < 2*count || xy <= 0) return 0;
    return (int64_t)xy * 2048 / energy;
}

int tas_remix_aligned(struct tas_remix_state *s, const int16_t *in, int16_t *out,
                      size_t frames, int max_lag, const int16_t *matrix)
{
    if (!s || !in || !out || max_lag < 1 || max_lag > TAS_REMIX_MAX_LAG ||
        !frames || frames > TAS_MAX_SAMPLES) return -EINVAL;
    int best = s->lag;
    if (best < -max_lag || best > max_lag) best = 0;
    int current = score(in, frames, max_lag, best);
    int highest = current, candidate = best;
    for (int d = -max_lag; d <= max_lag; ++d) {
        if (d == best) continue;
        int value = score(in, frames, max_lag, d);
        if (value > highest) {
            highest = value;
            candidate = d;
        }
    }
    /* Hysteresis reduces toggling on periodic inputs. */
    if (highest >= 512 && highest > current + 32) best = candidate;
    s->lag = best;
    unsigned delay = best < 0 ? -best : best;
    for (size_t i = 0; i < frames; ++i) {
        unsigned pos = s->pos;
        unsigned prev = (pos + TAS_REMIX_MAX_LAG - delay) % TAS_REMIX_MAX_LAG;
        int16_t l = in[2*i], r = in[2*i+1];
        int32_t left = best > 0 ? s->history[prev][0] : l;
        int32_t right = best < 0 ? s->history[prev][1] : r;
        int16_t pair[] = {(int16_t)left, (int16_t)right};
        out[i] = matrix ? mix(pair, matrix, 2) : (left + right) / 2;
        s->history[pos][0] = l;
        s->history[pos][1] = r;
        s->pos = (pos + 1) % TAS_REMIX_MAX_LAG;
    }
    return 0;
}
#endif
