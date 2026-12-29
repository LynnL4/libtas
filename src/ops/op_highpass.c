// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

static int process(struct tas_base_op *op, const uint8_t *in, size_t n,
                   uint8_t *out, size_t *written)
{
    int rc = pcm_check(op, in, n, written);
    if (rc) return rc;
    tas_highpass_process(op->state, (const int16_t *)in, (int16_t *)out,
                         pcm_frames(op, n), op->fmt.channels);
    return 0;
}

int tas_add_highpass(struct tas_pipeline *p, int cutoff_hz)
{
    if (!p) return -EINVAL;
    struct tas_highpass hp;
    int rc = tas_highpass_init(&hp, p->fmt.sample_rate, cutoff_hz);
    if (rc) return rc;
    rc = pcm_add(p, TAS_OP_HIGHPASS, 0, NULL, sizeof(hp) * p->fmt.channels, process);
    if (rc) return rc;
    struct tas_highpass *states = p->last_op->state;
    for (unsigned c = 0; c < p->fmt.channels; ++c) states[c] = hp;
    return 0;
}
