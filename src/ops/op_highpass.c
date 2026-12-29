// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    tas_highpass_process(op->state, (const int16_t *)in, (int16_t *)out);
    return 0;
}

int tas_add_highpass(struct tas_pipeline *p)
{
    struct tas_highpass hp = {0};
    return pcm_add(p, TAS_OP_HIGHPASS, 1, &hp, sizeof(hp), process);
}
