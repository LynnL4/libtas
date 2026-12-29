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
    if (!pipeline || channels < 1 || channels > 2) {
        TAS_LOG_ERROR("Invalid pipeline pointer\n");
        return -1;
    }

    /* Clear structure */
    memset(pipeline, 0, sizeof(*pipeline));

    /* Set format */
    pipeline->fmt.fourcc = fourcc;
    pipeline->fmt.sample_rate = sample_rate;
    pipeline->fmt.channels = channels;
    pipeline->fmt.frame_ms = TAS_CONFIG_FRAME_MS;

    /* Set input buffer (for file-based processing, deprecated for streaming) */
    /* For streaming, buffer should be NULL and size should be 0 */
    pipeline->user_context = (void *)buffer;  /* Reuse user_context for legacy buffer */

    /* Initialize performance stats */
    pipeline->input_bytes = size;
    pipeline->initial_fmt = pipeline->fmt;
    pipeline->perf_enabled = 1;
    pipeline->perf_min_us = UINT64_MAX;

    /* Validate format */
    if (!tas_format_validate(&pipeline->fmt)) {
        TAS_LOG_ERROR("Invalid format\n");
        return -1;
    }

    TAS_LOG_INFO("Pipeline initialized: %u Hz, %u ch, %u ms\n",
                 pipeline->fmt.sample_rate,
                 pipeline->fmt.channels,
                 pipeline->fmt.frame_ms);

    TAS_LOG_MEM("Pipeline structure: %zu bytes\n", sizeof(struct tas_pipeline));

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
        op_free(op);
        op = next;
    }

    for (int i = 0; i < 2; ++i) {
        if (!pipeline->external_buffers) tas_free(pipeline->scratch[i]);
        pipeline->scratch[i] = NULL;
        pipeline->capacity[i] = 0;
    }
    pipeline->external_buffers = false;
    pipeline->prepared = false;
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
    case TAS_OP_SOURCE:
        return tas_add_source(pipeline);
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_MIC_MERGE)
    case TAS_OP_MIC_MERGE:
        return tas_add_mic_merge(pipeline, !params_nb || params[0] != 0);
#endif
#if !defined(__ZEPHYR__) || defined(CONFIG_LIBTAS_HIGHPASS)
    case TAS_OP_HIGHPASS:
        return tas_add_highpass(pipeline);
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

int tas_pipeline_set_buffers(struct tas_pipeline *p, void *first, size_t first_size,
                             void *second, size_t second_size)
{
    if (!p || !first || !first_size || (!second && second_size) ||
        (uintptr_t)first % _Alignof(int16_t) || (uintptr_t)second % _Alignof(int16_t) ||
        (second && ((uintptr_t)first < (uintptr_t)second
            ? (uintptr_t)second - (uintptr_t)first < first_size
            : (uintptr_t)first - (uintptr_t)second < second_size))) return -EINVAL;
    if (p->scratch[0] || p->scratch[1]) return -EBUSY;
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
    tas_pipeline_reset(p);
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
    if (p->last_op && p->last_op->fmt.fourcc == TAS_FMT_PCM16 &&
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
        p->initial_fmt.fourcc != TAS_FMT_PCM16) return -EINVAL;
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
