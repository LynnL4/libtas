/**
 * @file pipeline.c
 * @brief Pipeline implementation for libtas
 */

#include <tas/pipeline.h>
#include "port.h"
#include <tas/operation.h>
#include <tas/formats.h>
#include <tas/config.h>
#include <tas/log.h>
#include <string.h>
#include <errno.h>

/* ==========================================================================
 * INTERNAL HELPERS
 * ========================================================================== */

/**
 * @brief Free an operation structure
 */
static void op_free(struct tas_base_op *op)
{
    if (!op) {
        return;
    }

    /* Call cleanup if present */
    if (op->cleanup) {
        op->cleanup(op);
    }

    /* Free state */
    if (op->state) {
        tas_free(op->state);
    }

    tas_free(op);
}

/**
 * @brief Initialize one stream and record its original input format
 */
int tas_pipeline_init(struct tas_pipeline *pipeline, uint32_t fourcc,
                      int sample_rate, int channels,
                      const uint8_t *buffer, size_t size)
{
    if (channels < 1 || channels > TAS_MAX_CHANNELS || sample_rate < TAS_MIN_RATE || sample_rate > TAS_MAX_RATE) return -EINVAL;
    struct tas_format fmt = {fourcc, sample_rate, channels, TAS_CONFIG_FRAME_MS, 0};
    if ((sample_rate * TAS_CONFIG_FRAME_MS) % 1000) {
        fmt.frame_ms = 0;
        fmt.frame_samples = (sample_rate * TAS_CONFIG_FRAME_MS + 500) / 1000;
    }
    int rc = tas_pipeline_init_format(pipeline, &fmt);
    if (rc) return rc;
    pipeline->user_context = (void *)buffer;
    pipeline->input_bytes = size;
    return 0;
}

int tas_pipeline_init_format(struct tas_pipeline *p, const struct tas_format *fmt)
{
    if (!p || !tas_format_validate(fmt)) return -EINVAL;
    struct tas_format input = *fmt;
    memset(p, 0, sizeof(*p));
    p->fmt = p->initial_fmt = input;
    p->perf_enabled = 1;
    p->perf_min_us = UINT64_MAX;
    return 0;
}

void tas_pipeline_reset(struct tas_pipeline *pipeline)
{
    struct tas_base_op *op;
    struct tas_base_op *next;

    if (!pipeline) {
        return;
    }

    /* Free all operations */
    op = pipeline->first_op;
    while (op) {
        next = op->next;
        if (!pipeline->arena) op_free(op);
        op = next;
    }

    for (int i = 0; i < 2; ++i) {
        if (!pipeline->arena && !pipeline->external_buffers) tas_free(pipeline->scratch[i]);
        pipeline->scratch[i] = NULL;
        pipeline->capacity[i] = 0;
    }
    pipeline->external_buffers = false;
    pipeline->prepared = false;
    pipeline->arena_used = 0;
    pipeline->result = NULL;
    pipeline->result_bytes = 0;
    pipeline->fmt = pipeline->initial_fmt;
    pipeline->first_op = NULL;
    pipeline->last_op = NULL;

    TAS_LOG_INFO("Pipeline reset\n");
}

int tas_pipeline_add(struct tas_pipeline *pipeline, enum tas_op_type type,
                     const int32_t *params, size_t params_nb)
{
    if (!pipeline || (params_nb && !params)) return -EINVAL;
    switch (type) {
#ifndef TAS_STATIC_ONLY
    case TAS_OP_SOURCE:
        return tas_add_source(pipeline);
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_CONVERT)
    case TAS_OP_CONVERT:
        return params_nb == 1 ? tas_add_convert(pipeline, params[0]) : -EINVAL;
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_REMIX)
    case TAS_OP_REMIX: {
        if (params_nb < 1 || params_nb > 2) return -EINVAL;
        struct tas_remix_config cfg = {.max_lag = params_nb == 2 ? params[1] : 0};
        return tas_add_remix(pipeline, params[0], &cfg);
    }
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_VOLUME)
    case TAS_OP_VOLUME:
        return params_nb == 1 ? tas_add_volume(pipeline, params[0]) : -EINVAL;
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_VAD)
    case TAS_OP_VAD:
        return params_nb == 2 ? tas_add_vad(pipeline, params[0], params[1]) : -EINVAL;
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_HIGHPASS)
    case TAS_OP_HIGHPASS:
        return tas_add_highpass(pipeline, params_nb ? params[0] : 100);
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_LIMITER)
    case TAS_OP_LIMITER:
        return tas_add_limiter(pipeline);
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_AGC)
    case TAS_OP_AGC:
        return params_nb == 3 ? tas_add_agc(pipeline, params[0], params[1], params[2]) : -EINVAL;
#endif
#ifdef CONFIG_LIBTAS_RESAMPLE
    case TAS_OP_RESAMPLE:
        return params_nb ? tas_add_resample(pipeline, params[0]) : -EINVAL;
#endif
#ifdef CONFIG_LIBTAS_SINK
    case TAS_OP_SINK:
        return tas_add_sink(pipeline);
#endif
#if TAS_CONFIG_ENABLE_NS
    case TAS_OP_NS:
        return params_nb >= 2 ? tas_add_ns(pipeline, params[0], params[1]) : -EINVAL;
#endif
#if TAS_CONFIG_ENABLE_OPUS
    case TAS_OP_OPUS_ENC:
        return params_nb ? tas_add_opus_enc(pipeline, params[0]) : -EINVAL;
#endif
#if TAS_CONFIG_ENABLE_OGG
    case TAS_OP_OGG_MUX:
        return tas_add_ogg_mux(pipeline);
#endif
    default:
        return -ENOTSUP;
    }
}

int tas_pipeline_set_arena(struct tas_pipeline *p, void *arena, size_t bytes)
{
    if (!p || !arena || !bytes || (uintptr_t)arena % _Alignof(struct tas_base_op))
        return -EINVAL;
    if (p->first_op || p->prepared || p->external_buffers) return -EBUSY;
    p->arena = arena;
    p->arena_size = bytes;
    p->arena_used = 0;
    return 0;
}

/* In arena mode only PCM nodes are admitted. Their state has no external
 * resources. Reserve each node plus its state as one aligned block. */
int tas_pcm_alloc(struct tas_pipeline *p, size_t bytes, struct tas_base_op **node)
{
    struct tas_base_op *op;
    if (p->arena) {
        if (p->prepared) return -EBUSY;
        size_t align = _Alignof(struct tas_base_op);
        size_t total = (sizeof(*op) + bytes + align - 1) / align * align;
        if (total > p->arena_size - p->arena_used) return -ENOSPC;
        op = (struct tas_base_op *)(p->arena + p->arena_used);
        p->arena_used += total;
        memset(op, 0, total);
        if (bytes) op->state = op + 1;
    } else {
        op = tas_calloc(1, sizeof(*op));
        if (!op) return -ENOMEM;
        if (bytes) {
            op->state = tas_calloc(1, bytes);
            if (!op->state) {
                tas_free(op);
                return -ENOMEM;
            }
        }
    }
    *node = op;
    return 0;
}

static bool overlap(const void *a, size_t na, const void *b, size_t nb)
{
    uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
    return na && nb && (x < y ? y-x < na : x-y < nb);
}

int tas_pipeline_set_buffers(struct tas_pipeline *p, void *first, size_t first_size,
                             void *second, size_t second_size)
{
    if (!p || !first || !first_size || (!!second != !!second_size) ||
        (uintptr_t)first % _Alignof(int16_t) || (uintptr_t)second % _Alignof(int16_t) ||
        overlap(first, first_size, second, second_size) ||
        overlap(p->arena, p->arena_size, first, first_size) ||
        overlap(p->arena, p->arena_size, second, second_size)) return -EINVAL;
    if (p->prepared || p->scratch[0] || p->scratch[1]) return -EBUSY;
    p->scratch[0] = first;
    p->capacity[0] = first_size;
    p->scratch[1] = second;
    p->capacity[1] = second_size;
    p->external_buffers = true;
    return 0;
}

int tas_pipeline_alloc(struct tas_pipeline *p)
{
    if (!p) return -EINVAL;
    if (p->prepared) return 0;
    size_t need[2] = {0, 0};
    unsigned i = 0;
    for (struct tas_base_op *op = p->first_op; op; op = op->next) {
        if (op != p->first_op && !op->in_place) i ^= 1;
        if (!op->process) return -EINVAL;
        if (op->data_size > need[i]) need[i] = op->data_size;
    }
    if (p->arena && !p->external_buffers) {
        if (need[1]) need[0] += need[0] % 2; /* Align PCM after odd packed widths. */
        size_t left = p->arena_size - p->arena_used;
        if (need[0] > left || need[1] > left - need[0]) return -ENOSPC;
        for (i = 0; i < 2; ++i) {
            if (need[i]) p->scratch[i] = p->arena + p->arena_used;
            p->capacity[i] = need[i];
            p->arena_used += need[i];
        }
    }
    for (i = 0; i < 2; ++i) {
        if (need[i] <= p->capacity[i]) continue;
        if (p->external_buffers) return -ENOSPC;
        uint8_t *next = tas_malloc(need[i]);
        if (!next) return -ENOMEM;
        tas_free(p->scratch[i]);
        p->scratch[i] = next;
        p->capacity[i] = need[i];
        p->result = NULL;
        p->result_bytes = 0;
    }
    p->prepared = true;
    return 0;
}

void tas_pipeline_free(struct tas_pipeline *p)
{
    if (!p) return;
    tas_pipeline_reset(p);
    p->arena = NULL;
    p->arena_size = 0;
}

static int run(struct tas_pipeline *p, const uint8_t *input, size_t n)
{
    if (!p) return -EINVAL;
    p->result = NULL;
    p->result_bytes = 0;
    if (!p->first_op) return 0;
    if (!input && n) return -EINVAL;
    int rc = tas_pipeline_alloc(p);
    if (rc) return rc;
    uint32_t start = tas_ticks();
    unsigned i = 0;
    for (struct tas_base_op *op = p->first_op; op; op = op->next) {
        if (op != p->first_op && !op->in_place) i ^= 1;
        size_t size = op->data_size;
        if (!n && op->type != TAS_OP_SOURCE) return -EINVAL;
        rc = op->process(op, input, n, p->scratch[i], &size);
        if (rc < 0) return rc;
        if (size > op->data_size) return -EOVERFLOW;
        input = p->scratch[i];
        n = size;
        if (!n) break;
    }
    p->result = input;
    p->result_bytes = n;
    if (p->perf_enabled) {
        uint64_t us = tas_us(tas_ticks() - start);
        p->perf_total_us += us;
        p->perf_frame_count++;
        p->perf_last_us = us;
        if (us > p->perf_max_us) p->perf_max_us = us;
        if (us < p->perf_min_us) p->perf_min_us = us;
    }
    return 0;
}

int tas_pipeline_process(struct tas_pipeline *p)
{
    return p ? run(p, p->user_context, p->input_bytes) : -EINVAL;
}

int tas_pipeline_process_frame(struct tas_pipeline *p, const uint8_t *input,
                               size_t n, uint8_t *output, size_t *size)
{
    if (!p || !output || !size) return -EINVAL;
    if (p->last_op && tas_format_bytes_per_sample(p->last_op->fmt.fourcc) &&
        *size < p->last_op->data_size) return -ENOSPC;
    int rc = run(p, input, n);
    if (rc) return rc;
    if (p->result_bytes > *size) return -ENOSPC;
    *size = p->result_bytes;
    if (*size) memmove(output, p->result, *size);
    return 0;
}

const uint8_t *tas_pipeline_process_stream(struct tas_pipeline *p,
                                           const uint8_t *input, size_t n,
                                           size_t *size)
{
    if (!size) return NULL;
    *size = 0;
    if (run(p, input, n)) return NULL;
    *size = p->result_bytes;
    return p->result;
}

const uint8_t *tas_pipeline_get_output(struct tas_pipeline *p, size_t *size)
{
    if (!p || !size) return NULL;
    *size = p->result_bytes;
    return p->result;
}

/* Get performance statistics */
int tas_pipeline_get_stats(struct tas_pipeline *pipeline, tas_perf_stats_t *stats)
{
    if (!pipeline || !stats) {
        return -1;
    }

    stats->total_us = pipeline->perf_total_us;
    stats->frame_count = pipeline->perf_frame_count;
    stats->last_us = pipeline->perf_last_us;
    stats->max_us = pipeline->perf_max_us;
    stats->min_us = (pipeline->perf_min_us == UINT64_MAX) ? 0 : pipeline->perf_min_us;

    /* Calculate average */
    if (pipeline->perf_frame_count > 0) {
        stats->avg_us_per_frame = pipeline->perf_total_us / pipeline->perf_frame_count;
    } else {
        stats->avg_us_per_frame = 0;
    }

    return 0;
}

/* Reset performance statistics */
int tas_pipeline_reset_stats(struct tas_pipeline *pipeline)
{
    if (!pipeline) {
        return -1;
    }

    pipeline->perf_total_us = 0;
    pipeline->perf_frame_count = 0;
    pipeline->perf_max_us = 0;
    pipeline->perf_min_us = UINT64_MAX;
    pipeline->perf_last_us = 0;

    return 0;
}

#ifdef __ZEPHYR__
int tas_pipeline_process_ring(struct tas_pipeline *p, struct ring_buf *input,
                              const uint8_t **out, size_t *bytes)
{
    if (!p || !input || !out || !bytes || !p->first_op ||
        !tas_format_bytes_per_sample(p->initial_fmt.fourcc)) return -EINVAL;
    *out = NULL;
    *bytes = 0;
    size_t need = tas_format_frame_size(&p->initial_fmt);
    if (ring_buf_size_get(input) < need) return -EAGAIN;
    uint8_t *frame;
    uint32_t n = ring_buf_get_claim(input, &frame, need);
    if (n != need) {
        ring_buf_get_finish(input, 0);
        return -ENOTSUP; /* wrap: size the ring in whole frames */
    }
    int rc = run(p, frame, n);
    int done = ring_buf_get_finish(input, rc ? 0 : n);
    if (rc || done) return rc ? rc : done;
    *out = p->result;
    *bytes = p->result_bytes;
    return 0;
}
#endif
