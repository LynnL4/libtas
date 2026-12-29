/**
 * @file types.h
 * @brief Core type definitions for libtas
 */

#ifndef TAS_TYPES_H
#define TAS_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#ifdef __ZEPHYR__
#include <zephyr/sys/ring_buffer.h>
#endif

/* ==========================================================================
 * AUDIO FORMAT
 * ========================================================================== */

/**
 * @brief Audio format structure
 */
struct tas_format {
    uint32_t fourcc;       /* Format identifier (FOURCC) */
    uint32_t sample_rate;  /* Sample rate in Hz */
    uint8_t  channels;      /* Interleaved PCM channels */
    uint8_t  frame_ms;      /* Exact duration, or 0 for sample-based blocks */
    uint16_t frame_samples; /* Samples per channel. Zero derives it from frame_ms. */
};

/* FOURCC format identifiers */
#define TAS_FMT_U8     0x20203855  /* Unsigned PCM, silence at 128 */
#define TAS_FMT_S24LE  0x34325350  /* Packed signed PCM, 3 bytes little endian */
#define TAS_FMT_S32LE  0x32335350  /* Signed PCM, 4 bytes little endian */
#define TAS_FMT_PCM16  0x31636D70  /* 'mpc1' - 16-bit PCM */
#define TAS_FMT_OPUS   0x7375704F  /* 'Opus' */
#define TAS_FMT_OGG    0x67674F20  /* 'Ogg ' */
#define TAS_FMT_WAV    0x56415720  /* 'WAV ' */

/* ==========================================================================
 * PERFORMANCE STATISTICS
 * ========================================================================== */

/**
 * @brief Pipeline performance statistics
 */
typedef struct {
    uint64_t total_us;       /* Total processing time */
    uint64_t frame_count;    /* Number of frames processed */
    uint64_t last_us;        /* Last frame processing time */
    uint64_t max_us;         /* Maximum frame processing time */
    uint64_t min_us;         /* Minimum frame processing time */
    uint64_t avg_us_per_frame; /* Average time per frame */
} tas_perf_stats_t;

/* ==========================================================================
 * FORWARD DECLARATIONS
 * ========================================================================== */

struct tas_base_op;
struct tas_ring;

/* ==========================================================================
 * PIPELINE STRUCTURE
 * ========================================================================== */

/**
 * @brief Pipeline structure
 */
struct tas_pipeline {
    /* Audio format */
    struct tas_format fmt;

    /* Operation chain */
    struct tas_base_op *first_op;
    struct tas_base_op *last_op;

    /* User context */
    void *user_context;
    size_t input_bytes;
    struct tas_format initial_fmt;
    /* Alternating, per-instance workspaces allocated before streaming. */
    uint8_t *scratch[2];
    size_t capacity[2];
    bool external_buffers;
    bool prepared;
    uint8_t *arena;
    size_t arena_size, arena_used;
    const uint8_t *result;
    size_t result_bytes;

    /* Performance statistics */
    int perf_enabled;
    uint64_t perf_total_us;
    uint64_t perf_frame_count;
    uint64_t perf_last_us;
    uint64_t perf_max_us;
    uint64_t perf_min_us;
};

/* ==========================================================================
 * BASE OPERATION STRUCTURE
 * ========================================================================== */

/**
 * @brief Base operation structure
 * All operations inherit from this
 */
struct tas_base_op {
    /* Operation type */
    int type;

    /* Audio format for this operation */
    struct tas_format fmt;

    /* Operation state */
    void *state;

    uint8_t input_channels;
    bool variable_frames; /* output length can vary after resampling */
    bool in_place; /* may overwrite the previous stage's owned output */

    /* Function pointers */
    int (*process)(struct tas_base_op *op,
                   const uint8_t *input, size_t input_size,
                   uint8_t *output, size_t *output_size);
    void (*cleanup)(struct tas_base_op *op);

    /* Size information */
    size_t frame_size;  /* Input frame size */
    size_t data_size;   /* Expected output data size */

    /* Chain linkage */
    struct tas_base_op *next;
};

/* ==========================================================================
 * SOURCE/SINK CONFIGURATION STRUCTURES
 * ========================================================================== */

/**
 * @brief Source configuration for streaming mode
 */
struct tas_source_config {
    int sample_rate;
    int channels;
    int frame_ms;
    void *user_data;
};

/**
 * @brief Sink configuration for streaming mode
 */
struct tas_sink_config {
    int sample_rate;
    int channels;
    int frame_ms;
    size_t write_chunk_size;
    void *user_data;
};

#endif /* TAS_TYPES_H */
