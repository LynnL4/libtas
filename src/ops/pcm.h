// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_OP_PCM_H
#define TAS_OP_PCM_H
#include <tas/dsp.h>
#include <tas/operation.h>
#include "../port.h"
#include <errno.h>
#include <string.h>

/* Common framing and lifetime for the fixed-size PCM kernels. */
static inline int pcm_add(struct tas_pipeline *p, enum tas_op_type type,
                          unsigned channels, const void *state, size_t bytes,
                          int (*process)(struct tas_base_op *, const uint8_t *,
                                         size_t, uint8_t *, size_t *))
{
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || p->fmt.channels != channels ||
        p->fmt.sample_rate != TAS_DSP_RATE || p->fmt.frame_ms != 20)
        return -EINVAL;
    struct tas_base_op *op = tas_calloc(1, sizeof(*op));
    if (!op) return -ENOMEM;
    if (bytes) {
        op->state = tas_malloc(bytes);
        if (!op->state) {
            tas_free(op);
            return -ENOMEM;
        }
        memcpy(op->state, state, bytes);
    }
    op->type = type;
    op->process = process;
    op->in_place = true;
    op->data_size = TAS_DSP_SAMPLES * sizeof(int16_t);
    op->frame_size = op->data_size * channels;
    op->fmt = p->fmt;
    op->fmt.channels = 1;
    tas_append(p, op);
    return 0;
}

static inline int pcm_check(const struct tas_base_op *op, const uint8_t *in,
                            size_t n, size_t *written)
{
    if (n != op->frame_size || (uintptr_t)in % _Alignof(int16_t)) return -EINVAL;
    if (*written < op->data_size) return -ENOSPC;
    *written = op->data_size;
    return 0;
}
#endif
