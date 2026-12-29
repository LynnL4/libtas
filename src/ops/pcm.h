// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_OP_PCM_H
#define TAS_OP_PCM_H
#include <tas/dsp.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include "../port.h"
#include <errno.h>
#include <string.h>

/* Common framing and lifetime for the PCM kernels. */
static inline int pcm_add(struct tas_pipeline *p, enum tas_op_type type,
                          unsigned outputs, const void *state, size_t bytes,
                          int (*process)(struct tas_base_op *, const uint8_t *,
                                         size_t, uint8_t *, size_t *))
{
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || !tas_format_validate(&p->fmt) ||
        outputs > TAS_MAX_CHANNELS)
        return -EINVAL;
    struct tas_base_op *op;
    int rc = tas_pcm_alloc(p, bytes, &op);
    if (rc) return rc;
    if (bytes && state) memcpy(op->state, state, bytes);
    op->type = type;
    op->process = process;
    op->input_channels = p->fmt.channels;
    op->variable_frames = p->last_op && p->last_op->variable_frames;
    op->in_place = true;
    op->frame_size = tas_format_frame_size(&p->fmt);
    op->fmt = p->fmt;
    if (outputs) op->fmt.channels = outputs;
    op->data_size = tas_format_frame_size(&op->fmt);
    tas_append(p, op);
    return 0;
}

static inline size_t pcm_frames(const struct tas_base_op *op, size_t n)
{
    return n / (sizeof(int16_t) * op->input_channels);
}

/* Use the actual number of samples for fractional resampler output. */
static inline unsigned pcm_ms(const struct tas_base_op *op, size_t n)
{
    uint32_t rate = op->fmt.sample_rate;
    unsigned ms = (pcm_frames(op, n) * 1000 + rate / 2) / rate;
    return ms ? ms : 1;
}

static inline int pcm_check(const struct tas_base_op *op, const uint8_t *in,
                            size_t n, size_t *written)
{
    if (!n || n > op->frame_size || (!op->variable_frames && n != op->frame_size) ||
        n % (sizeof(int16_t) * op->input_channels) ||
        (uintptr_t)in % _Alignof(int16_t)) return -EINVAL;
    size_t required = pcm_frames(op, n) * op->fmt.channels * sizeof(int16_t);
    if (*written < required) return -ENOSPC;
    *written = required;
    return 0;
}
#endif
