/**
 * @file op_resample.c
 * @brief Audio resample operation (up/down sampling)
 *
 * Memory: ~56 bytes (state struct)
 *
 * Resampling algorithm: Linear interpolation
 * - Simple and fast
 * - Good quality for small ratio changes
 * - No external dependencies
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/config.h>
#include <tas/formats.h>
#include <tas/log.h>
#include <zephyr/kernel.h>
#include <string.h>

/* Resample state */
struct resample_state {
    int src_rate;           /* Source sample rate */
    int dst_rate;           /* Destination sample rate */
    int channels;           /* Number of channels */
    double ratio;           /* dst_rate / src_rate */
    double phase;           /* Current phase for interpolation */
    int16_t prev_sample[2]; /* Previous sample for each channel */

    /* Buffer management */
    size_t input_frame_size;   /* Input frame size in bytes */
    size_t output_frame_size;  /* Output frame size in bytes */

    struct tas_format fmt;  /* Output format */
    int initialized;
};

/**
 * @brief Linear interpolation resample function
 *
 * For upsampling (ratio > 1): Interpolate between samples
 * For downsampling (ratio < 1): Skip samples with averaging
 */
static int resample_process(struct tas_base_op *op,
                            const uint8_t *input, size_t input_size,
                            uint8_t *output, size_t *output_size)
{
    struct resample_state *state = (struct resample_state *)op->state;
    const int16_t *in_samples = (const int16_t *)input;
    int16_t *out_samples = (int16_t *)output;
    size_t in_count = input_size / (state->channels * sizeof(int16_t));
    size_t out_count = 0;
    size_t out_max = *output_size / sizeof(int16_t);
    size_t in_idx = 0;
    double phase = state->phase;

    if (!state || !state->initialized) {
        TAS_LOG_ERROR("Resampler not initialized\n");
        return -1;
    }

    /* Resample using linear interpolation */
    while (in_idx < in_count && out_count < out_max) {
        /* Get integer and fractional parts of phase */
        size_t idx0 = (size_t)phase;
        double frac = phase - idx0;

        /* Check if we have enough input samples */
        if (idx0 >= in_count) {
            break;
        }

        /* Process each channel */
        for (int ch = 0; ch < state->channels; ch++) {
            size_t sample_idx = idx0 * state->channels + ch;

            if (sample_idx >= in_count) {
                break;
            }

            int16_t s0 = state->prev_sample[ch];
            int16_t s1 = in_samples[sample_idx];

            /* Save current sample for next iteration */
            state->prev_sample[ch] = s1;

            /* Linear interpolation */
            int32_t interp = (int32_t)(s0 * (1.0 - frac) + s1 * frac);

            /* Clamp to 16-bit range */
            if (interp > 32767) interp = 32767;
            if (interp < -32768) interp = -32768;

            out_samples[out_count++] = (int16_t)interp;
        }

        /* Advance phase */
        phase += state->ratio;

        /* If phase goes beyond input, advance input index */
        if (phase >= in_count) {
            break;
        }
    }

    /* Save phase for next call */
    state->phase = phase;

    /* Reset phase if we've consumed all input */
    if (in_idx >= in_count) {
        state->phase = 0;
    }

    *output_size = out_count * sizeof(int16_t);

    return 0;
}

/* Cleanup function */
static void resample_cleanup(struct tas_base_op *op)
{
    if (op && op->state) {
        struct resample_state *state = (struct resample_state *)op->state;

        TAS_LOG_MEM("Resample: freed state (%zu bytes)\n", sizeof(*state));
        k_free(op->state);
        op->state = NULL;
    }
}

/**
 * @brief Add resample operation to pipeline
 *
 * @param pipeline Pipeline structure
 * @param target_rate Target sample rate in Hz
 * @return 0 on success, negative on error
 */
int tas_add_resample(struct tas_pipeline *pipeline, int target_rate)
{
    struct tas_base_op *op;
    struct resample_state *state;

    if (!pipeline) {
        TAS_LOG_ERROR("Invalid pipeline\n");
        return -1;
    }

    TAS_LOG_INFO("Adding resample operation: %d Hz -> %d Hz\n",
                 pipeline->fmt.sample_rate, target_rate);

    if (target_rate <= 0 || target_rate > 96000) {
        TAS_LOG_ERROR("Invalid target sample rate: %d\n", target_rate);
        return -1;
    }

    if (pipeline->fmt.sample_rate == target_rate) {
        TAS_LOG_WARN("Source and target rates are the same, resampling not needed\n");
        return -1;
    }

    /* Create operation */
    op = (struct tas_base_op *)k_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct resample_state *)k_calloc(1, sizeof(struct resample_state));
    if (!state) {
        k_free(op);
        return -1;
    }

    /* Calculate ratio */
    state->src_rate = pipeline->fmt.sample_rate;
    state->dst_rate = target_rate;
    state->channels = pipeline->fmt.channels;
    state->ratio = (double)target_rate / (double)state->src_rate;
    state->phase = 0.0;
    memset(state->prev_sample, 0, sizeof(state->prev_sample));

    /* Calculate frame sizes */
    state->input_frame_size = (state->src_rate * pipeline->fmt.frame_ms / 1000) *
                               state->channels * sizeof(int16_t);

    state->output_frame_size = (target_rate * pipeline->fmt.frame_ms / 1000) *
                                state->channels * sizeof(int16_t);

    /* Setup output format */
    state->fmt = pipeline->fmt;
    state->fmt.sample_rate = target_rate;

    state->initialized = 1;

    /* Setup operation */
    op->type = TAS_OP_RESAMPLE;
    op->fmt = state->fmt;
    op->state = state;
    op->process = resample_process;
    op->cleanup = resample_cleanup;
    op->frame_size = state->output_frame_size;
    op->data_size = state->output_frame_size;

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    /* Update pipeline format */
    pipeline->fmt = state->fmt;

    TAS_LOG_INFO("Resample: %d Hz -> %d Hz\n",
                 state->src_rate, state->dst_rate);
    if (state->ratio > 1.0) {
        TAS_LOG_INFO("Resample: upsampling\n");
    } else {
        TAS_LOG_INFO("Resample: downsampling\n");
    }
    TAS_LOG_MEM("Resample: state = %zu bytes\n", sizeof(*state));

    return 0;
}
