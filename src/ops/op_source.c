/**
 * @file op_source.c
 * @brief Audio source operation (WAV file reader and streaming source)
 *
 * Memory: ~2 KB (WAV parsing buffer)
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/port.h>
#include <tas/config.h>
#include <tas/formats.h>
#include <tas/log.h>
#include <string.h>

/* WAV header structure (simplified) */
struct wav_header {
    uint8_t  riff[4];           /* "RIFF" */
    uint32_t file_size;
    uint8_t  wave[4];           /* "WAVE" */
    uint8_t  fmt[4];            /* "fmt " */
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    uint8_t  data[4];           /* "data" */
    uint32_t data_size;
} __attribute__((packed));

/* Source operation state */
struct source_state {
    /* File-based source */
    tas_file_t *file;           /* Input file handle */
    const uint8_t *data;        /* Input data pointer (for memory-based) */
    size_t size;                /* Total size (for memory-based) */
    size_t offset;              /* Current offset */
    size_t data_start;          /* Start of PCM data */

    /* Streaming source */
    int is_streaming;           /* Streaming mode flag */
    void *user_data;            /* User data for callback */
    size_t frame_size;          /* Frame size in bytes */

    struct tas_format fmt;      /* Audio format */
    int initialized;            /* Initialization flag */
};

/* Process function for source operation */
static int source_process(struct tas_base_op *op,
                          const uint8_t *input, size_t input_size,
                          uint8_t *output, size_t *output_size)
{
    struct source_state *state = (struct source_state *)op->state;
    size_t frame_size;
    size_t available;
    size_t to_copy;

    (void)input;
    (void)input_size;

    if (!state || !state->initialized) {
        TAS_LOG_ERROR("Source not initialized\n");
        return -1;
    }

    frame_size = tas_format_frame_size(&state->fmt);
    if (frame_size == 0) {
        return -1;
    }

    /* Streaming mode: input is provided via pipeline input */
    if (state->is_streaming) {
        /* For streaming, input comes from the pipeline frame input.
         * The source operation just passes through the input data. */
        if (input && input_size > 0) {
            to_copy = (frame_size < input_size) ? frame_size : input_size;
            memcpy(output, input, to_copy);
            *output_size = to_copy;
        } else {
            *output_size = 0;
        }
        return 0;
    }

    /* File/memory mode: read from internal buffer */
    available = state->size - state->offset;
    to_copy = (frame_size < available) ? frame_size : available;

    if (to_copy == 0) {
        /* End of data */
        *output_size = 0;
        return 0;
    }

    /* Copy PCM data */
    memcpy(output, state->data + state->offset, to_copy);
    state->offset += to_copy;

    *output_size = to_copy;

    TAS_LOG_DEBUG("Source: processed %zu bytes\n", to_copy);

    return 0;
}

/* Cleanup function */
static void source_cleanup(struct tas_base_op *op)
{
    if (op && op->state) {
        struct source_state *state = (struct source_state *)op->state;

        /* Close file if open */
        if (state->file) {
            tas_port_file_close(state->file);
            state->file = NULL;
        }

        TAS_LOG_MEM("Source: freed state (%zu bytes)\n", sizeof(*state));
        tas_free(op->state);
        op->state = NULL;
    }
}

int tas_add_source(struct tas_pipeline *pipeline)
{
    struct tas_base_op *op;
    struct source_state *state;
    const struct wav_header *hdr;
    const uint8_t *buffer;
    size_t size;

    TAS_LOG_INFO("Adding source operation\n");

    if (!pipeline || !pipeline->user_context) {
        TAS_LOG_ERROR("Invalid pipeline or no input data\n");
        return -1;
    }

    /* Get buffer from user_context (legacy API) */
    buffer = (const uint8_t *)pipeline->user_context;
    /* For legacy API, we need to know the size.
     * This is a limitation - caller must use streaming API instead. */
    size = 1024 * 1024;  /* Default to 1MB for legacy */

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct source_state *)tas_calloc(1, sizeof(struct source_state));
    if (!state) {
        tas_free(op);
        return -1;
    }

    /* Parse WAV header */
    if (size < sizeof(struct wav_header)) {
        TAS_LOG_ERROR("Input too small for WAV header\n");
        tas_free(state);
        tas_free(op);
        return -1;
    }

    hdr = (const struct wav_header *)buffer;

    /* Validate RIFF/WAVE */
    if (memcmp(hdr->riff, "RIFF", 4) != 0 ||
        memcmp(hdr->wave, "WAVE", 4) != 0) {
        TAS_LOG_ERROR("Invalid WAV file (missing RIFF/WAVE)\n");
        tas_free(state);
        tas_free(op);
        return -1;
    }

    /* Check format */
    if (hdr->audio_format != 1) {
        TAS_LOG_ERROR("Only PCM format supported (got %u)\n", hdr->audio_format);
        tas_free(state);
        tas_free(op);
        return -1;
    }

    /* Fill state */
    state->data = buffer;
    state->size = size;
    state->data_start = sizeof(struct wav_header);
    state->offset = state->data_start;
    state->is_streaming = 0;
    state->file = NULL;

    state->fmt.fourcc = TAS_FMT_PCM16;
    state->fmt.sample_rate = hdr->sample_rate;
    state->fmt.channels = hdr->channels;
    state->fmt.frame_ms = 20;  /* Default */

    state->initialized = 1;

    /* Setup operation */
    op->type = TAS_OP_SOURCE;
    op->fmt = state->fmt;
    op->state = state;
    op->process = source_process;
    op->cleanup = source_cleanup;
    op->frame_size = (hdr->sample_rate * 20 / 1000) * hdr->channels * 2;
    op->data_size = op->frame_size;

    TAS_LOG_INFO("Source: %u Hz, %u ch, %u-bit\n",
                 hdr->sample_rate, hdr->channels, hdr->bits_per_sample);
    TAS_LOG_INFO("Source: data size = %zu bytes\n",
                 state->size - state->data_start);
    TAS_LOG_MEM("Source: state = %zu bytes\n", sizeof(*state));

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    /* Update pipeline format */
    pipeline->fmt = state->fmt;

    return 0;
}

/* Streaming source with callback-based input */
int tas_add_stream_source(struct tas_pipeline *pipeline,
                          const struct tas_source_config *config)
{
    struct tas_base_op *op;
    struct source_state *state;
    size_t frame_size;

    TAS_LOG_INFO("Adding stream source operation\n");

    if (!pipeline || !config) {
        return -1;
    }

    /* Calculate frame size */
    frame_size = (config->sample_rate * config->frame_ms / 1000) *
                 config->channels * 2;  /* 16-bit PCM */

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct source_state *)tas_calloc(1, sizeof(struct source_state));
    if (!state) {
        tas_free(op);
        return -1;
    }

    /* Fill state */
    state->is_streaming = 1;
    state->user_data = config->user_data;
    state->frame_size = frame_size;
    state->file = NULL;
    state->data = NULL;

    state->fmt.fourcc = TAS_FMT_PCM16;
    state->fmt.sample_rate = config->sample_rate;
    state->fmt.channels = config->channels;
    state->fmt.frame_ms = config->frame_ms;

    state->initialized = 1;

    /* Setup operation */
    op->type = TAS_OP_SOURCE;
    op->fmt = state->fmt;
    op->state = state;
    op->process = source_process;
    op->cleanup = source_cleanup;
    op->frame_size = frame_size;
    op->data_size = frame_size;

    /* Update pipeline format */
    pipeline->fmt = state->fmt;

    TAS_LOG_INFO("Stream source: %d Hz, %d ch, %d ms frame\n",
                 config->sample_rate, config->channels, config->frame_ms);
    TAS_LOG_INFO("Stream source: frame_size = %zu bytes\n", frame_size);
    TAS_LOG_MEM("Stream source: state = %zu bytes\n", sizeof(*state));

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    return 0;
}
