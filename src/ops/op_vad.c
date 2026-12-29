// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

struct detector {
    struct tas_vad level;
    uint16_t threshold, hangover_ms;
};

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    struct detector *s = op->state;
    rc = tas_vad_process(&s->level, (const int16_t *)in, n / sizeof(int16_t),
                         pcm_ms(op, n), s->threshold, s->hangover_ms);
    if (!rc && in != out) memcpy(out, in, n);
    return rc;
}

int tas_add_vad(struct tas_pipeline *p, int threshold, int hangover_ms)
{
    if (threshold < 1 || threshold > 32768 || hangover_ms < 0 || hangover_ms > 65535)
        return -EINVAL;
    struct detector s = {.threshold = threshold, .hangover_ms = hangover_ms};
    return pcm_add(p, TAS_OP_VAD, 0, &s, sizeof(s), process);
}

int tas_vad_get(const struct tas_pipeline *p, struct tas_vad *result)
{
    if (!p || !result) return -EINVAL;
    for (const struct tas_base_op *op = p->first_op; op; op = op->next) {
        if (op->type == TAS_OP_VAD) {
            const struct detector *s = op->state;
            *result = s->level;
            return 0;
        }
    }
    return -ENOENT;
}
