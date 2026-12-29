// SPDX-License-Identifier: Apache-2.0
#include <tas/operation.h>
#include <tas/formats.h>
#include "../port.h"
#include "opus_internal.h"
#include <errno.h>
#include <opus.h>

struct opus_enc_state {
    OpusEncoder *enc;
    uint16_t preskip;
};

uint16_t tas_opus_preskip(const struct tas_base_op *op)
{
    const struct opus_enc_state *s = op->state;
    return s->preskip;
}

static int process(struct tas_base_op *op, const uint8_t *input, size_t n,
                   uint8_t *output, size_t *size)
{
    struct opus_enc_state *s = op->state;
    if ((uintptr_t)input % _Alignof(int16_t) ||
        n != op->frame_size * op->fmt.channels * sizeof(int16_t)) return -EINVAL;
    int bytes = opus_encode(s->enc, (const int16_t *)input, op->frame_size,
                            output, *size);
    if (bytes < 0) return -EIO;
    *size = bytes;
    return 0;
}

static void cleanup(struct tas_base_op *op)
{
    struct opus_enc_state *s = op->state;
    opus_encoder_destroy(s->enc);
}

int tas_add_opus_enc(struct tas_pipeline *p, int bitrate)
{
    if (p && p->arena) return -ENOTSUP;
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || bitrate < 0) return -EINVAL;
    if (p->fmt.channels > 2 || (p->last_op && p->last_op->variable_frames))
        return -ENOTSUP;
    uint32_t samples = tas_format_frame_samples(&p->fmt);
    if (!samples || samples * 1000 % p->fmt.sample_rate) return -EINVAL;
    int ms = samples * 1000 / p->fmt.sample_rate;
    if (ms != 10 && ms != 20 && ms != 40 && ms != 60) return -EINVAL;
    struct tas_base_op *op = tas_calloc(1, sizeof(*op));
    struct opus_enc_state *s = tas_calloc(1, sizeof(*s));
    int rc = -ENOMEM;
    if (!op || !s) goto fail;

    int error;
    s->enc = opus_encoder_create(p->fmt.sample_rate, p->fmt.channels,
                                 OPUS_APPLICATION_VOIP, &error);
    if (!s->enc) {
        if (error != OPUS_ALLOC_FAIL) rc = -EINVAL;
        goto fail;
    }
    opus_int32 lookahead;
    if ((bitrate && opus_encoder_ctl(s->enc, OPUS_SET_BITRATE(bitrate))) ||
        opus_encoder_ctl(s->enc, OPUS_SET_COMPLEXITY(5)) ||
        opus_encoder_ctl(s->enc, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE)) ||
        opus_encoder_ctl(s->enc, OPUS_GET_LOOKAHEAD(&lookahead))) {
        rc = -EINVAL;
        opus_encoder_destroy(s->enc);
        goto fail;
    }
    s->preskip = lookahead * 48000 / p->fmt.sample_rate;
    op->type = TAS_OP_OPUS_ENC;
    op->fmt = p->fmt;
    op->fmt.fourcc = TAS_FMT_OPUS;
    op->fmt.frame_ms = ms;
    op->state = s;
    op->process = process;
    op->cleanup = cleanup;
    op->frame_size = p->fmt.sample_rate * ms / 1000; /* samples per channel */
    op->data_size = 1275;
    tas_append(p, op);
    return 0;
fail:
    tas_free(s);
    tas_free(op);
    return rc;
}

static OpusEncoder *encoder(struct tas_pipeline *p)
{
    for (struct tas_base_op *op = p ? p->first_op : NULL; op; op = op->next) {
        if (op->type == TAS_OP_OPUS_ENC) {
            struct opus_enc_state *s = op->state;
            return s->enc;
        }
    }
    return NULL;
}

int tas_opus_enc_set_bitrate(struct tas_pipeline *p, int bitrate)
{
    OpusEncoder *enc = encoder(p);
    return enc && !opus_encoder_ctl(enc, OPUS_SET_BITRATE(bitrate)) ? 0 : -EINVAL;
}

int tas_opus_enc_set_complexity(struct tas_pipeline *p, int complexity)
{
    OpusEncoder *enc = encoder(p);
    return enc && !opus_encoder_ctl(enc, OPUS_SET_COMPLEXITY(complexity)) ? 0 : -EINVAL;
}

int tas_opus_enc_set_max_bandwidth(struct tas_pipeline *p, int bandwidth)
{
    OpusEncoder *enc = encoder(p);
    return enc && !opus_encoder_ctl(enc, OPUS_SET_MAX_BANDWIDTH(bandwidth)) ? 0 : -EINVAL;
}

int tas_opus_enc_set_vbr(struct tas_pipeline *p, int enable)
{
    OpusEncoder *enc = encoder(p);
    return enc && !opus_encoder_ctl(enc, OPUS_SET_VBR(enable)) ? 0 : -EINVAL;
}
