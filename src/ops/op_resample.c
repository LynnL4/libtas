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
    bool started;
    int16_t prev[];
};

static int process(struct tas_base_op *op, const uint8_t *input, size_t bytes,
                   uint8_t *output, size_t *size)
{
    struct resampler *s = op->state;
    size_t ch = op->fmt.channels;
    size_t stride = ch * sizeof(int16_t);
    if (!bytes || bytes > op->frame_size || (!op->variable_frames && bytes != op->frame_size) ||
        bytes % stride ||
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
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || rate < TAS_MIN_RATE || rate > TAS_MAX_RATE ||
        !tas_format_validate(&p->fmt) || (uint32_t)rate == p->fmt.sample_rate)
        return -EINVAL;
    uint32_t src = p->fmt.sample_rate;
    uint64_t scaled = (uint64_t)tas_format_frame_samples(&p->fmt) * rate;
    struct tas_format fmt = p->fmt;
    fmt.sample_rate = rate;
    fmt.frame_samples = (scaled + src - 1) / src;
    if (scaled % src) fmt.frame_ms = 0;
    if (!tas_format_validate(&fmt)) return -EINVAL;

    struct tas_base_op *op;
    int rc = tas_pcm_alloc(p, sizeof(struct resampler) + fmt.channels * sizeof(int16_t), &op);
    if (rc) return rc;
    struct resampler *s = op->state;
    s->src = src;
    s->dst = rate;
    op->type = TAS_OP_RESAMPLE;
    op->process = process;
    op->frame_size = tas_format_frame_size(&p->fmt);
    op->fmt = fmt;
    op->variable_frames = scaled % src || (p->last_op && p->last_op->variable_frames);
    op->data_size = tas_format_frame_size(&fmt);
    tas_append(p, op);
    return 0;
}
