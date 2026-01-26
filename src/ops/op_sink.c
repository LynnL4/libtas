/**
 * @file op_sink.c
 * @brief Audio sink operation (WAV file writer with chunking)
 *
 * Memory: ~2 KB (WAV output buffer + write buffer)
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/port.h>
#include <tas/config.h>
#include <tas/formats.h>
#include <tas/log.h>
#include <string.h>

/* WAV header structure */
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

/* Sink operation state */
struct sink_state {
    tas_file_t *file;           /* Output file handle */
    struct wav_header header;   /* WAV header */
    size_t data_written;        /* Total data bytes written */
    int header_written;         /* Header written flag */
    int header_finalized;       /* Header finalized flag */
    struct tas_format fmt;      /* Audio format */
};

/* Write WAV header to file */
static int write_wav_header(struct sink_state *state)
{
    uint16_t bits_per_sample;
    uint16_t block_align;
    uint32_t byte_rate;

    if (!state) {
        return -1;
    }

    /* Fill header */
    memcpy(state->header.riff, "RIFF", 4);
    memcpy(state->header.wave, "WAVE", 4);
    memcpy(state->header.fmt, "fmt ", 4);
    memcpy(state->header.data, "data", 4);

    state->header.fmt_size = 16;
    state->header.audio_format = 1;  /* PCM */

    /* Assume 16-bit PCM */
    bits_per_sample = 16;
    block_align = state->fmt.channels * (bits_per_sample / 8);
    byte_rate = state->fmt.sample_rate * block_align;

    state->header.channels = state->fmt.channels;
    state->header.sample_rate = state->fmt.sample_rate;
    state->header.byte_rate = byte_rate;
    state->header.block_align = block_align;
    state->header.bits_per_sample = bits_per_sample;

    /* Data size and file size (will be updated on finalize) */
    state->header.data_size = 0;
    state->header.file_size = 0;

    /* Write header to file */
    if (tas_port_file_write(state->file, &state->header,
                            sizeof(struct wav_header)) != sizeof(struct wav_header)) {
        return -1;
    }

    state->header_written = 1;

    TAS_LOG_DEBUG("WAV header written\n");

    return 0;
}

/* Finalize WAV header with actual sizes */
static int finalize_wav_header(struct sink_state *state)
{
    if (!state || !state->header_written || state->header_finalized) {
        return -1;
    }

    /* Update header with actual sizes */
    state->header.data_size = state->data_written;
    state->header.file_size = sizeof(struct wav_header) - 8 + state->data_written;

    /* Note: We can't seek back to update the header in streaming mode.
     * The caller should handle this if needed. */

    state->header_finalized = 1;

    TAS_LOG_DEBUG("WAV header finalized: data_size=%zu, file_size=%u\n",
                  state->data_written, state->header.file_size);

    return 0;
}

/* Process function for sink operation */
static int sink_process(struct tas_base_op *op,
                        const uint8_t *input, size_t input_size,
                        uint8_t *output, size_t *output_size)
{
    struct sink_state *state = (struct sink_state *)op->state;
    ssize_t written;

    (void)output;

    if (!state) {
        return -1;
    }

    /* Write header if not done */
    if (!state->header_written) {
        if (write_wav_header(state) < 0) {
            return -1;
        }
    }

    /* Write data to file (with chunking support) */
    written = tas_port_file_write(state->file, input, input_size);
    if (written < 0) {
        TAS_LOG_ERROR("Failed to write to file\n");
        return -1;
    }

    state->data_written += written;
    *output_size = written;

    TAS_LOG_DEBUG("Sink: wrote %zd bytes (total: %zu)\n", written, state->data_written);

    return 0;
}

/* Cleanup function - finalize and close */
static void sink_cleanup(struct tas_base_op *op)
{
    struct sink_state *state;

    if (!op || !op->state) {
        return;
    }

    state = (struct sink_state *)op->state;

    /* Finalize header */
    finalize_wav_header(state);

    /* Close file */
    if (state->file) {
        tas_port_file_close(state->file);
        state->file = NULL;
    }

    TAS_LOG_MEM("Sink: freed state (%zu bytes)\n", sizeof(*state));
    tas_free(op->state);
    op->state = NULL;
}

int tas_add_sink(struct tas_pipeline *pipeline)
{
    struct tas_base_op *op;
    struct sink_state *state;

    TAS_LOG_INFO("Adding sink operation\n");

    if (!pipeline) {
        return -1;
    }

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct sink_state *)tas_calloc(1, sizeof(struct sink_state));
    if (!state) {
        tas_free(op);
        return -1;
    }

    state->fmt = pipeline->fmt;
    state->file = NULL;
    state->header_written = 0;
    state->header_finalized = 0;
    state->data_written = 0;

    /* Setup operation */
    op->type = TAS_OP_SINK;
    op->fmt = state->fmt;
    op->state = state;
    op->process = sink_process;
    op->cleanup = sink_cleanup;
    op->frame_size = 0;
    op->data_size = 0;

    TAS_LOG_MEM("Sink: state = %zu bytes\n", sizeof(*state));

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    return 0;
}

/* Streaming sink with file output */
int tas_add_stream_sink(struct tas_pipeline *pipeline,
                        const struct tas_sink_config *config,
                        const char *path)
{
    struct tas_base_op *op;
    struct sink_state *state;
    tas_file_t *file;

    TAS_LOG_INFO("Adding stream sink operation: %s\n", path ? path : "(null)");

    if (!pipeline || !config) {
        return -1;
    }

    /* Open output file */
    file = tas_port_file_open(path ? path : "output.wav",
                              TAS_FILE_WRITE,
                              config->write_chunk_size,
                              config->user_data);
    if (!file) {
        TAS_LOG_ERROR("Failed to open output file: %s\n", path ? path : "output.wav");
        return -1;
    }

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        tas_port_file_close(file);
        return -1;
    }

    /* Create state */
    state = (struct sink_state *)tas_calloc(1, sizeof(struct sink_state));
    if (!state) {
        tas_free(op);
        tas_port_file_close(file);
        return -1;
    }

    state->file = file;
    state->fmt.fourcc = TAS_FMT_PCM16;
    state->fmt.sample_rate = config->sample_rate;
    state->fmt.channels = config->channels;
    state->fmt.frame_ms = config->frame_ms;
    state->header_written = 0;
    state->header_finalized = 0;
    state->data_written = 0;

    /* Setup operation */
    op->type = TAS_OP_SINK;
    op->fmt = state->fmt;
    op->state = state;
    op->process = sink_process;
    op->cleanup = sink_cleanup;
    op->frame_size = 0;
    op->data_size = 0;

    /* Update pipeline format */
    pipeline->fmt = state->fmt;

    TAS_LOG_MEM("Stream sink: state = %zu bytes, chunk_size = %zu\n",
                sizeof(*state), config->write_chunk_size);

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    return 0;
}
