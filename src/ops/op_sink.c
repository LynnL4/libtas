/**
 * @file op_sink.c
 * @brief Audio sink operation (WAV file writer with chunking)
 *
 * Memory: ~2 KB (WAV output buffer + write buffer)
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/config.h>
#include <tas/formats.h>
#include <tas/log.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include <string.h>
#include <sys/types.h>

/* File mode enum (local to this file) */
enum tas_file_mode {
    TAS_FILE_READ = 1,
    TAS_FILE_WRITE = 2,
    TAS_FILE_APPEND = 3,
};

/* File wrapper structure for chunking support */
struct tas_file {
    struct fs_file_t zfp;          /* Zephyr file handle */
    enum tas_file_mode mode;        /* Open mode */
    size_t chunk_size;              /* Buffer size for chunked writes */
    uint8_t *buffer;                /* Write buffer */
    size_t buffer_pos;              /* Current position in buffer */
};

/* Static file operations */
static struct fs_file_t *get_zephyr_fp(struct tas_file *file)
{
    return &file->zfp;
}

static struct tas_file *tas_file_open(const char *path, enum tas_file_mode mode,
                                      size_t chunk_size)
{
    struct tas_file *file;
    int flags;
    int ret;

    file = (struct tas_file *)k_malloc(sizeof(struct tas_file));
    if (!file) {
        return NULL;
    }

    memset(file, 0, sizeof(struct tas_file));
    file->mode = mode;
    file->chunk_size = chunk_size;

    /* Determine fs_open flags */
    switch (mode) {
    case TAS_FILE_READ:
        flags = FS_O_READ;
        break;
    case TAS_FILE_WRITE:
        flags = FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC;
        break;
    case TAS_FILE_APPEND:
        flags = FS_O_CREATE | FS_O_WRITE | FS_O_APPEND;
        break;
    default:
        k_free(file);
        return NULL;
    }

    ret = fs_open(get_zephyr_fp(file), path, flags);
    if (ret < 0) {
        k_free(file);
        return NULL;
    }

    /* Allocate buffer if chunking is enabled */
    if (chunk_size > 0 && mode != TAS_FILE_READ) {
        file->buffer = (uint8_t *)k_malloc(chunk_size);
        if (!file->buffer) {
            fs_close(get_zephyr_fp(file));
            k_free(file);
            return NULL;
        }
        file->buffer_pos = 0;
    }

    return file;
}

static ssize_t tas_file_write(struct tas_file *file, const void *data, size_t size)
{
    ssize_t total_written = 0;
    const uint8_t *ptr = (const uint8_t *)data;

    if (!file || !data) {
        return -1;
    }

    if (file->chunk_size > 0 && file->mode != TAS_FILE_READ) {
        /* Chunked writing: buffer until chunk_size, then write */
        while (size > 0) {
            size_t space = file->chunk_size - file->buffer_pos;
            size_t to_copy = (size < space) ? size : space;

            memcpy(file->buffer + file->buffer_pos, ptr, to_copy);
            file->buffer_pos += to_copy;
            ptr += to_copy;
            size -= to_copy;
            total_written += to_copy;

            /* Flush if buffer is full */
            if (file->buffer_pos >= file->chunk_size) {
                ssize_t written = fs_write(get_zephyr_fp(file),
                                           file->buffer,
                                           file->buffer_pos);
                if (written < 0) {
                    return written;
                }
                file->buffer_pos = 0;
            }
        }
    } else {
        /* Direct write */
        total_written = fs_write(get_zephyr_fp(file), data, size);
    }

    return total_written;
}

static int tas_file_flush(struct tas_file *file)
{
    int ret = 0;

    if (!file) {
        return -1;
    }

    /* Flush buffer if needed */
    if (file->buffer_pos > 0) {
        ssize_t written = fs_write(get_zephyr_fp(file),
                                   file->buffer,
                                   file->buffer_pos);
        if (written < 0) {
            ret = (int)written;
        } else {
            file->buffer_pos = 0;
        }
    }

    return ret;
}

static int tas_file_close(struct tas_file *file)
{
    int ret = 0;

    if (!file) {
        return 0;
    }

    /* Flush any buffered data */
    tas_file_flush(file);

    /* Close file */
    if (fs_close(get_zephyr_fp(file)) < 0) {
        ret = -1;
    }

    /* Free buffer */
    if (file->buffer) {
        k_free(file->buffer);
    }

    /* Free file structure */
    k_free(file);

    return ret;
}

/* Use tas_file_t as alias for our file struct */
typedef struct tas_file tas_file_t;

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
    if (tas_file_write(state->file, &state->header,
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
    written = tas_file_write(state->file, input, input_size);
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
        tas_file_close(state->file);
        state->file = NULL;
    }

    TAS_LOG_MEM("Sink: freed state (%zu bytes)\n", sizeof(*state));
    k_free(op->state);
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
    op = (struct tas_base_op *)k_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct sink_state *)k_calloc(1, sizeof(struct sink_state));
    if (!state) {
        k_free(op);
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
    file = tas_file_open(path ? path : "output.wav",
                              TAS_FILE_WRITE,
                              config->write_chunk_size);
    if (!file) {
        TAS_LOG_ERROR("Failed to open output file: %s\n", path ? path : "output.wav");
        return -1;
    }

    /* Create operation */
    op = (struct tas_base_op *)k_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        tas_file_close(file);
        return -1;
    }

    /* Create state */
    state = (struct sink_state *)k_calloc(1, sizeof(struct sink_state));
    if (!state) {
        k_free(op);
        tas_file_close(file);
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
