// SPDX-License-Identifier: Apache-2.0
/* Interleaved integer formats. Align the most significant bits to preserve
 * full scale. Narrowing discards low bits without dithering. */
#include <tas/operation.h>
#include <tas/formats.h>
#include "../port.h"
#include <errno.h>
#include <string.h>

static uint32_t unpack(const uint8_t *p, unsigned width)
{
    if (width == 1) return (uint32_t)(p[0] ^ 128u) << 24;
    if (width == 2) {
        uint16_t value;
        memcpy(&value, p, sizeof value);
        return (uint32_t)value << 16;
    }
    uint32_t value = 0;
    for (unsigned i = 0; i < width; ++i) value |= (uint32_t)p[i] << (8*i);
    return value << (8*(4-width));
}

static void pack(uint8_t *p, unsigned width, uint32_t x)
{
    if (width == 1) {
        p[0] = (x >> 24) ^ 128u;
    } else if (width == 2) {
        uint16_t value = x >> 16;
        memcpy(p, &value, sizeof value);
    } else {
        x >>= 8*(4-width);
        for (unsigned i = 0; i < width; ++i) p[i] = x >> (8*i);
    }
}

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    unsigned dst = tas_format_bytes_per_sample(op->fmt.fourcc);
    unsigned src = op->frame_size * dst / op->data_size;
    if (!n || n > op->frame_size || (!op->variable_frames && n != op->frame_size) ||
        n % (src * op->fmt.channels)) return -EINVAL;
    size_t count = n / src;
    if (*written < count * dst) return -ENOSPC;
    for (size_t k = 0; k < count; ++k) {
        size_t i = dst > src ? count - k - 1 : k;
        pack(out + i*dst, dst, unpack(in + i*src, src));
    }
    *written = count * dst;
    return 0;
}

int tas_add_convert(struct tas_pipeline *p, uint32_t fourcc)
{
    if (!p || !tas_format_frame_size(&p->fmt) || !tas_format_bytes_per_sample(fourcc) ||
        p->fmt.fourcc == fourcc) return -EINVAL;
    struct tas_base_op *op;
    int rc = tas_pcm_alloc(p, 0, &op);
    if (rc) return rc;
    op->type = TAS_OP_CONVERT;
    op->process = process;
    op->in_place = true;
    op->variable_frames = p->last_op && p->last_op->variable_frames;
    op->frame_size = tas_format_frame_size(&p->fmt);
    op->fmt = p->fmt;
    op->fmt.fourcc = fourcc;
    op->data_size = tas_format_frame_size(&op->fmt);
    tas_append(p, op);
    return 0;
}
