// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    tas_mic_merge((const int16_t *)in, (int16_t *)out, *(bool *)op->state);
    return 0;
}

int tas_add_mic_merge(struct tas_pipeline *p, bool align)
{
    return pcm_add(p, TAS_OP_MIC_MERGE, 2, &align, sizeof(align), process);
}
