// SPDX-License-Identifier: Apache-2.0
/* One input sample of delay permits interpolation across frame boundaries.
 * The integer phase is measured in units of 1/dst_rate input samples.
 * This is a linear interpolator, not an anti-aliasing filter. */
#include <tas/pipeline.h>
#include <tas/formats.h>
#include "../port.h"
#include <errno.h>

struct resampler {
    uint32_t src, dst, phase;
    int16_t prev[2];
    bool started;
};

static int process(struct tas_base_op *op, const uint8_t *input, size_t bytes,
                   uint8_t *output, size_t *size)
{
    struct resampler *s = op->state;
    size_t ch = op->fmt.channels;
    size_t stride = ch * sizeof(int16_t);
    if (!bytes || bytes > op->frame_size || bytes % stride ||
        (uintptr_t)input % _Alignof(int16_t)) return -EINVAL;
    const int16_t *in = (const int16_t *)input;
    int16_t *out = (int16_t *)output;
    size_t written = 0;
    if (!s->started) {
        for (size_t c = 0; c < ch; ++c) s->prev[c] = in[c];
        s->started = true;
    }
    for (size_t i = 0; i < bytes; i += stride, in += ch) {
        while (s->phase < s->dst) {
            if (*size - written < stride) return -ENOSPC;
            for (size_t c = 0; c < ch; ++c) {
                int32_t delta = (int32_t)in[c] - s->prev[c];
                *out++ = s->prev[c] + (int64_t)delta * s->phase / s->dst;
            }
            s->phase += s->src;
            written += stride;
        }
        s->phase -= s->dst;
        for (size_t c = 0; c < ch; ++c) s->prev[c] = in[c];
    }
    *size = written;
    return 0;
}

int tas_add_resample(struct tas_pipeline *p, int rate)
{
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || rate < 8000 || rate > 48000 ||
        !tas_format_validate(&p->fmt) || (uint32_t)rate == p->fmt.sample_rate ||
        rate * p->fmt.frame_ms % 1000) return -EINVAL;
    struct tas_base_op *op = tas_calloc(1, sizeof(*op));
    if (!op) return -ENOMEM;
    struct resampler *s = tas_calloc(1, sizeof(*s));
    if (!s) {
        tas_free(op);
        return -ENOMEM;
    }
    s->src = p->fmt.sample_rate;
    s->dst = rate;
    op->type = TAS_OP_RESAMPLE;
    op->state = s;
    op->process = process;
    op->frame_size = tas_format_frame_size(&p->fmt);
    op->fmt = p->fmt;
    op->fmt.sample_rate = rate;
    op->data_size = tas_format_frame_size(&op->fmt);
    tas_append(p, op);
    return 0;
}
