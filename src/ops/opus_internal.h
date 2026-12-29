// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_OPUS_INTERNAL_H
#define TAS_OPUS_INTERNAL_H
#include <tas/types.h>
/* Encoder lookahead expressed in the 48 kHz Ogg Opus clock. */
uint16_t tas_opus_preskip(const struct tas_base_op *op);
#endif
