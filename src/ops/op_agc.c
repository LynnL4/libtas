// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    tas_agc_process(op->state, (const int16_t *)in, (int16_t *)out,
                    pcm_frames(op, n), op->fmt.channels, pcm_ms(op, n));
    return 0;
}

int tas_add_agc(struct tas_pipeline *p, int target, int gate, int max_gain_q8)
{
    struct tas_agc agc;
    int rc = tas_agc_init(&agc, target, gate, max_gain_q8);
    if (rc) return rc;
    return pcm_add(p, TAS_OP_AGC, 0, &agc, sizeof(agc), process);
}
