// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

struct volume { int16_t current, target; };

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    struct volume *v = op->state;
    rc = tas_volume_process((const int16_t *)in, (int16_t *)out, pcm_frames(op, n),
                            op->fmt.channels, v->current, v->target);
    if (!rc) v->current = v->target;
    return rc;
}

int tas_add_volume(struct tas_pipeline *p, int gain_q8)
{
    if (gain_q8 < 0 || gain_q8 > 4096) return -EINVAL;
    struct volume v = {gain_q8, gain_q8};
    return pcm_add(p, TAS_OP_VOLUME, 0, &v, sizeof(v), process);
}

int tas_volume_set(struct tas_pipeline *p, int gain_q8)
{
    if (!p || gain_q8 < 0 || gain_q8 > 4096) return -EINVAL;
    for (struct tas_base_op *op = p->first_op; op; op = op->next) {
        if (op->type == TAS_OP_VOLUME) {
            struct volume *v = op->state;
            v->target = gain_q8;
            return 0;
        }
    }
    return -ENOENT;
}
