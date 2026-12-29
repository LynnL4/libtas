// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    tas_limiter_process((const int16_t *)in, (int16_t *)out, n / sizeof(int16_t));
    return 0;
}

int tas_add_limiter(struct tas_pipeline *p)
{
    return pcm_add(p, TAS_OP_LIMITER, 0, NULL, 0, process);
}
