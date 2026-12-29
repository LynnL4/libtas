// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_PORT_H
#define TAS_PORT_H
#include <tas/types.h>
#ifdef __ZEPHYR__
#include <zephyr/kernel.h>
#define tas_malloc k_malloc
#define tas_calloc k_calloc
#define tas_free k_free
static inline uint32_t tas_ticks(void) { return k_cycle_get_32(); }
static inline uint64_t tas_us(uint32_t delta) { return k_cyc_to_us_floor64(delta); }
#else
#include <stdlib.h>
#include <time.h>
#define tas_malloc malloc
#define tas_calloc calloc
#define tas_free free
static inline uint32_t tas_ticks(void) { return (uint32_t)clock(); }
static inline uint64_t tas_us(uint32_t delta) { return (uint64_t)delta * 1000000 / CLOCKS_PER_SEC; }
#endif

static inline void tas_append(struct tas_pipeline *p, struct tas_base_op *op)
{
    if (p->last_op) p->last_op->next = op;
    else p->first_op = op;
    p->last_op = op;
    p->fmt = op->fmt;
    p->prepared = false;
    p->result = NULL;
    p->result_bytes = 0;
}
#endif
