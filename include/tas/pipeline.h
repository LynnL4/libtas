/**
 * @file pipeline.h
 * @brief Pipeline API for libtas
 *
 * Main API for creating, configuring, and running audio processing pipelines.
 */

#ifndef TAS_PIPELINE_H
#define TAS_PIPELINE_H

#include <tas/types.h>
#include <tas/operation.h>

/* ==========================================================================
 * PIPELINE INITIALIZATION
 * ========================================================================== */

/**
 * @brief Initialize pipeline
 * @param pipeline Pipeline structure to initialize
 * @param fourcc Audio format FOURCC
 * @param sample_rate Sample rate in Hz
 * @param channels Number of channels
 * @param buffer Input buffer (for legacy file-based mode)
 * @param size Buffer size (for legacy file-based mode)
 * @return 0 on success, negative on error
 *
 * Note: For streaming mode, pass NULL for buffer and 0 for size.
 */
int tas_pipeline_init(struct tas_pipeline *pipeline, uint32_t fourcc,
                      int sample_rate, int channels,
                      const uint8_t *buffer, size_t size);

/**
 * @brief Initialize a stream with an explicit frame duration.
 */
int tas_pipeline_init_format(struct tas_pipeline *p, const struct tas_format *fmt);

/**
 * @brief Reset pipeline (free all operations)
 * @param pipeline Pipeline structure
 */
void tas_pipeline_reset(struct tas_pipeline *pipeline);

/* ==========================================================================
 * PIPELINE CONFIGURATION
 * ========================================================================== */

/**
 * @brief Add operation to pipeline
 * @param pipeline Pipeline structure
 * @param type Operation type
 * @param params Operation parameters
 * @param params_nb Number of parameters
 * @return 0 on success, negative on error
 */
int tas_pipeline_add(struct tas_pipeline *pipeline, enum tas_op_type type,
                     const int32_t *params, size_t params_nb);

/**
 * @brief Reserve up to two reusable work buffers. Call after building the chain
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_pipeline_alloc(struct tas_pipeline *pipeline);

/* Optional fixed storage for PCM nodes, state and workspaces. Set before
 * adding nodes. No heap fallback. Use aligned storage disjoint from input.
 * Supports built-in DSP and resampling. Bind external workspaces separately
 * only if disjoint. Reset rewinds the arena. Free detaches it. */
int tas_pipeline_set_arena(struct tas_pipeline *p, void *arena, size_t bytes);

/* Optional aligned caller-owned frame buffers. Set before alloc/processing.
 * Do not overlap buffers or process inputs. Use NULL,0 for an unused second
 * slot. Operations can still allocate state at chain construction time. */
int tas_pipeline_set_buffers(struct tas_pipeline *pipeline, void *first, size_t first_size,
                             void *second, size_t second_size);

/**
 * @brief Free pipeline resources
 * @param pipeline Pipeline structure
 */
void tas_pipeline_free(struct tas_pipeline *pipeline);

/* ==========================================================================
 * PIPELINE PROCESSING
 * ========================================================================== */

/**
 * @brief Process pipeline (legacy file-based mode)
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 *
 * Deprecated: Use tas_pipeline_process_frame() for streaming.
 */
int tas_pipeline_process(struct tas_pipeline *pipeline);

/**
 * @brief Process one frame (streaming mode)
 * @param pipeline Pipeline structure
 * @param input Input buffer
 * @param input_size Input size
 * @param output Output buffer
 * @param output_size Capacity on entry, bytes written on success
 * @return 0 on success, negative on error
 *
 * This is the recommended API for real-time audio processing.
 */
int tas_pipeline_process_frame(struct tas_pipeline *pipeline,
                                const uint8_t *input, size_t input_size,
                                uint8_t *output, size_t *output_size);

/**
 * @brief Process and get output pointer (zero-copy)
 * @param pipeline Pipeline structure
 * @param input Input buffer
 * @param input_size Input size
 * @param output_size Output size pointer
 * @return Pointer to output data (valid until next call)
 *
 * Returns a pointer to an internal buffer. The buffer is valid
 * until the next processing, configuration, reset or free on this pipeline.
 */
const uint8_t *tas_pipeline_process_stream(struct tas_pipeline *pipeline,
                                           const uint8_t *input, size_t input_size,
                                           size_t *output_size);

/**
 * @brief Get pipeline output (deprecated)
 * @param pipeline Pipeline structure
 * @param out_size Output size pointer
 * @return Output data pointer
 *
 * Deprecated: Use streaming API instead.
 */
const uint8_t *tas_pipeline_get_output(struct tas_pipeline *pipeline, size_t *out_size);

/* ==========================================================================
 * PERFORMANCE STATISTICS
 * ========================================================================== */

/**
 * @brief Get pipeline performance statistics
 * @param pipeline Pipeline structure
 * @param stats Statistics structure to fill
 * @return 0 on success, negative on error
 */
int tas_pipeline_get_stats(struct tas_pipeline *pipeline, tas_perf_stats_t *stats);

/**
 * @brief Initialize a stream with an explicit frame duration.
 */
int tas_pipeline_init_format(struct tas_pipeline *p, const struct tas_format *fmt);

/**
 * @brief Reset pipeline performance statistics
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_pipeline_reset_stats(struct tas_pipeline *pipeline);

#ifdef __ZEPHYR__
/* Single-consumer frame claim. Size an aligned byte ring in whole frames.
 * -EAGAIN leaves incomplete input queued. A split frame returns -ENOTSUP.
 * Borrowed output has the same lifetime as tas_pipeline_process_stream. */
int tas_pipeline_process_ring(struct tas_pipeline *pipeline, struct ring_buf *input,
                              const uint8_t **output, size_t *size);
#endif

#endif /* TAS_PIPELINE_H */
