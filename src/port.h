// SPDX-License-Identifier: Apache-2.0
#ifndef TAS_PORT_H
#define TAS_PORT_H
#include <tas/types.h>
#if defined(TAS_STATIC_ONLY) || (defined(__ZEPHYR__) && CONFIG_HEAP_MEM_POOL_SIZE == 0)
static inline void *tas_malloc(size_t n) { (void)n; return NULL; }
static inline void *tas_calloc(size_t n, size_t size) { (void)n; (void)size; return NULL; }
static inline void tas_free(void *p) { (void)p; }
#elif defined(__ZEPHYR__)
#define tas_malloc k_malloc
#define tas_calloc k_calloc
#define tas_free k_free
#else
#include <stdlib.h>
#define tas_malloc malloc
#define tas_calloc calloc
#define tas_free free
#endif

#ifdef __ZEPHYR__
#include <zephyr/kernel.h>
static inline uint32_t tas_ticks(void) { return k_cycle_get_32(); }
static inline uint64_t tas_us(uint32_t delta) { return k_cyc_to_us_floor64(delta); }
#elif defined(TAS_STATIC_ONLY)
static inline uint32_t tas_ticks(void) { return 0; }
static inline uint64_t tas_us(uint32_t delta) { (void)delta; return 0; }
#else
#include <time.h>
static inline uint32_t tas_ticks(void) { return (uint32_t)clock(); }
static inline uint64_t tas_us(uint32_t delta) { return (uint64_t)delta * 1000000 / CLOCKS_PER_SEC; }
#endif

int tas_pcm_alloc(struct tas_pipeline *p, size_t bytes, struct tas_base_op **node);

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
