/**
 * @file pipeline.c
 * @brief Pipeline implementation for libtas
 *
 * Memory: ~256 bytes for pipeline structure
 */

#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <zephyr/sys/ring_buffer.h>
#include <tas/config.h>
#include <tas/log.h>
#include <zephyr/kernel.h>
#include <string.h>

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
        k_free(op->state);
    }

    /* Free ring buffer if dynamically allocated */
    if (op->ring.buffer) {
        k_free(op->ring.buffer);
    }

    k_free(op);
}

/**
 * @brief Calculate frame size in bytes
 */
static size_t calculate_frame_size(const struct tas_format *fmt)
{
    size_t bytes_per_sample;

    bytes_per_sample = tas_format_bytes_per_sample(fmt->fourcc);
    if (bytes_per_sample == 0) {
        /* For compressed formats, assume worst case */
        bytes_per_sample = 2;
    }

    return (fmt->sample_rate * fmt->channels * bytes_per_sample * fmt->frame_ms) / 1000;
}

/* ==========================================================================
 * PUBLIC API
 * ========================================================================== */

int tas_pipeline_init(struct tas_pipeline *pipeline, uint32_t fourcc,
                      int sample_rate, int channels,
                      const uint8_t *buffer, size_t size)
{
    if (!pipeline) {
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
    /* Note: We don't store size directly anymore - it's managed by operations */

    /* Initialize performance stats */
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

    pipeline->first_op = NULL;
    pipeline->last_op = NULL;

    TAS_LOG_INFO("Pipeline reset\n");
}

int tas_pipeline_add(struct tas_pipeline *pipeline, enum tas_op_type type,
                     const int32_t *params, size_t params_nb)
{
    int ret;

    (void)params;
    (void)params_nb;

    if (!pipeline) {
        TAS_LOG_ERROR("Invalid pipeline pointer\n");
        return -1;
    }

    /* Call operation-specific add function */
    /* Each function is responsible for creating and adding the operation */
    switch (type) {
    case TAS_OP_SOURCE:
        ret = tas_add_source(pipeline);
        break;

    case TAS_OP_SINK:
        ret = tas_add_sink(pipeline);
        break;

    case TAS_OP_NS:
#if TAS_CONFIG_ENABLE_NS
        if (params_nb < 2) {
            TAS_LOG_ERROR("NS requires 2 parameters\n");
            return -1;
        }
        ret = tas_add_ns(pipeline, (int)params[0], (int)params[1]);
#else
        TAS_LOG_WARN("NS not enabled (SpeexDSP not available)\n");
        ret = -1;
#endif
        break;

    case TAS_OP_OPUS_ENC:
#if TAS_CONFIG_ENABLE_OPUS
        if (params_nb < 1) {
            TAS_LOG_ERROR("Opus enc requires 1 parameter\n");
            return -1;
        }
        ret = tas_add_opus_enc(pipeline, (int)params[0]);
#else
        TAS_LOG_WARN("Opus not enabled (libopus not available)\n");
        ret = -1;
#endif
        break;

    case TAS_OP_OGG_MUX:
#if TAS_CONFIG_ENABLE_OGG
        ret = tas_add_ogg_mux(pipeline);
#else
        TAS_LOG_WARN("Ogg not enabled (libogg not available)\n");
        ret = -1;
#endif
        break;

    case TAS_OP_DEREVERB:
    case TAS_OP_AGC:
    case TAS_OP_RESAMPLE:
    case TAS_OP_VOLUME:
    case TAS_OP_VAD:
    case TAS_OP_OPUS_DEC:
    case TAS_OP_OGG_DEMUX:
    default:
        TAS_LOG_ERROR("Unsupported operation type: %d\n", type);
        ret = -1;
        break;
    }

    return ret;
}

int tas_pipeline_alloc(struct tas_pipeline *pipeline)
{
    struct tas_base_op *op;
    size_t ring_size = TAS_CONFIG_RING_SIZE;

    if (!pipeline) {
        return -1;
    }

    /* Allocate ring buffers for each operation */
    for (op = pipeline->first_op; op; op = op->next) {
        if (op->ring.buffer == NULL) {
            op->ring.buffer = (uint8_t *)k_malloc(ring_size);
            if (!op->ring.buffer) {
                TAS_LOG_ERROR("Failed to allocate ring buffer\n");
                return -1;
            }

            ring_buf_init(&op->ring, ring_size, op->ring.buffer);

            TAS_LOG_MEM("Ring buffer: %zu bytes for op type=%d\n",
                        ring_size, op->type);
        }
    }

    TAS_LOG_INFO("Pipeline allocation complete\n");

    return 0;
}

void tas_pipeline_free(struct tas_pipeline *pipeline)
{
    tas_pipeline_reset(pipeline);
}

int tas_pipeline_process(struct tas_pipeline *pipeline)
{
    struct tas_base_op *op;
    const uint8_t *input;
    uint8_t *output;
    size_t input_size;
    size_t output_size;
    int ret;

    if (!pipeline) {
        return -1;
    }

    if (!pipeline->first_op) {
        TAS_LOG_WARN("Empty pipeline, nothing to process\n");
        return 0;
    }

    /* Legacy mode: use buffer from user_context */
    /* For streaming mode, use tas_pipeline_process_frame() instead */
    input = (const uint8_t *)pipeline->user_context;
    input_size = calculate_frame_size(&pipeline->fmt);

    /* Process each operation */
    for (op = pipeline->first_op; op; op = op->next) {
        if (!op->process) {
            TAS_LOG_ERROR("Operation has no process function\n");
            return -1;
        }

        /* Allocate output buffer */
        output_size = op->data_size;
        output = (uint8_t *)k_malloc(output_size);
        if (!output) {
            TAS_LOG_ERROR("Failed to allocate output buffer\n");
            return -1;
        }

        /* Process */
        ret = op->process(op, input, input_size, output, &output_size);
        if (ret < 0) {
            TAS_LOG_ERROR("Operation failed: type=%d\n", op->type);
            k_free(output);
            return ret;
        }

        /* Chain output to next input */
        if (op->next) {
            /* Write to next operation's ring buffer */
            ring_buf_put(&op->next->ring, output, output_size);
            k_free(output);

            /* Get read pointer for zero-copy access */
            uint8_t *read_ptr;
            uint32_t read_len = ring_buf_get_claim(&op->next->ring, &read_ptr, op->next->ring.size);
            input = read_ptr;
            input_size = output_size;
        } else {
            /* Last operation: output is final result */
            k_free(output);
        }
    }

    TAS_LOG_DEBUG("Pipeline process complete\n");

    return 0;
}

/* Streaming API: Process one frame */
int tas_pipeline_process_frame(struct tas_pipeline *pipeline,
                                const uint8_t *input, size_t input_size,
                                uint8_t *output, size_t *output_size)
{
    struct tas_base_op *op;
    const uint8_t *current_input;
    uint8_t *current_output;
    size_t current_input_size;
    size_t current_output_size;
    int ret;
    uint64_t start_time, end_time, elapsed_us;

    if (!pipeline || !output || !output_size) {
        return -1;
    }

    if (!pipeline->first_op) {
        TAS_LOG_WARN("Empty pipeline, nothing to process\n");
        *output_size = 0;
        return 0;
    }

    /* Start performance measurement */
    start_time = k_uptime_get();

    current_input = input;
    current_input_size = input_size;
    current_output = NULL;
    current_output_size = 0;

    /* Process each operation */
    for (op = pipeline->first_op; op; op = op->next) {
        if (!op->process) {
            TAS_LOG_ERROR("Operation has no process function\n");
            return -1;
        }

        /* Allocate output buffer for this operation */
        current_output_size = op->data_size ? op->data_size : current_input_size * 2;
        current_output = (uint8_t *)k_malloc(current_output_size);
        if (!current_output) {
            TAS_LOG_ERROR("Failed to allocate output buffer\n");
            return -1;
        }

        /* Process this operation */
        ret = op->process(op, current_input, current_input_size,
                          current_output, &current_output_size);
        if (ret < 0) {
            TAS_LOG_ERROR("Operation failed: type=%d\n", op->type);
            k_free(current_output);
            return ret;
        }

        /* Chain output to next input */
        if (op->next) {
            /* Free previous input buffer (if not the original input) */
            if (current_input != input) {
                k_free((void *)current_input);
            }

            /* Output becomes next input */
            current_input = current_output;
            current_input_size = current_output_size;
        } else {
            /* Last operation: copy to output buffer */
            if (current_output_size > *output_size) {
                TAS_LOG_ERROR("Output buffer too small: need %zu, have %zu\n",
                              current_output_size, *output_size);
                k_free(current_output);
                return -1;
            }
            memcpy(output, current_output, current_output_size);
            *output_size = current_output_size;
            k_free(current_output);
        }
    }

    /* End performance measurement */
    end_time = k_uptime_get();
    elapsed_us = (end_time - start_time) * 1000;  /* Convert ms to us */

    /* Update performance statistics */
    if (pipeline->perf_enabled) {
        pipeline->perf_total_us += elapsed_us;
        pipeline->perf_frame_count++;
        pipeline->perf_last_us = elapsed_us;

        if (elapsed_us > pipeline->perf_max_us) {
            pipeline->perf_max_us = elapsed_us;
        }
        if (elapsed_us < pipeline->perf_min_us) {
            pipeline->perf_min_us = elapsed_us;
        }
    }

    TAS_LOG_DEBUG("Pipeline frame process complete: %zu bytes, %llu us\n",
                  *output_size, (unsigned long long)elapsed_us);

    return 0;
}

/* Streaming API: Process and get output pointer (zero-copy) */
const uint8_t *tas_pipeline_process_stream(struct tas_pipeline *pipeline,
                                           const uint8_t *input, size_t input_size,
                                           size_t *output_size)
{
    static uint8_t *static_buffer = NULL;
    static size_t static_buffer_size = 0;
    int ret;

    if (!pipeline || !output_size) {
        return NULL;
    }

    /* Allocate static buffer if needed */
    if (!static_buffer || static_buffer_size < input_size * 2) {
        if (static_buffer) {
            k_free(static_buffer);
        }
        static_buffer_size = input_size * 2;
        static_buffer = (uint8_t *)k_malloc(static_buffer_size);
        if (!static_buffer) {
            return NULL;
        }
    }

    /* Process frame */
    *output_size = static_buffer_size;
    ret = tas_pipeline_process_frame(pipeline, input, input_size,
                                      static_buffer, output_size);
    if (ret < 0) {
        return NULL;
    }

    return static_buffer;
}

const uint8_t *tas_pipeline_get_output(struct tas_pipeline *pipeline, size_t *out_size)
{
    (void)pipeline;
    (void)out_size;

    /* Deprecated: use streaming API instead */
    TAS_LOG_WARN("tas_pipeline_get_output is deprecated, use streaming API\n");

    return NULL;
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
