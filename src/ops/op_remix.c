// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    size_t frames = pcm_frames(op, n);
    unsigned inputs = op->input_channels;
    return tas_remix((const int16_t *)in, (int16_t *)out, frames,
                     inputs, op->fmt.channels, op->state);
}

#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_REMIX_ALIGN)
struct aligned_mix {
    struct tas_remix_state history;
    int16_t matrix[2];
    int max_lag;
};

static int downmix(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    struct aligned_mix *s = op->state;
    return tas_remix_aligned(&s->history, (const int16_t *)in, (int16_t *)out,
                             pcm_frames(op, n), s->max_lag, s->matrix);
}
#endif

int tas_add_remix(struct tas_pipeline *p, int outputs, const struct tas_remix_config *cfg)
{
    if (!p || outputs < 1 || outputs > TAS_MAX_CHANNELS) return -EINVAL;
    unsigned inputs = p->fmt.channels;
    const int16_t *matrix = cfg ? cfg->matrix_q14 : NULL;
    size_t count = matrix ? inputs * outputs : 0;
    if (cfg && cfg->matrix_len != count) return -EINVAL;
    if (!matrix && inputs != 1 && outputs != 1 && inputs != (unsigned)outputs)
        return -EINVAL;
    if (!cfg || !cfg->max_lag)
        return pcm_add(p, TAS_OP_REMIX, outputs, matrix, count * sizeof(*matrix), process);
    if (p->fmt.channels != 2 || outputs != 1 ||
        cfg->max_lag < 1 || cfg->max_lag > TAS_REMIX_MAX_LAG) return -EINVAL;
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_REMIX_ALIGN)
    struct aligned_mix s = {
        .max_lag = cfg->max_lag,
        .matrix = {TAS_MIX_ONE / 2, TAS_MIX_ONE / 2},
    };
    if (matrix) memcpy(s.matrix, matrix, sizeof(s.matrix));
    return pcm_add(p, TAS_OP_REMIX, 1, &s, sizeof(s), downmix);
#else
    return -ENOTSUP;
#endif
}
