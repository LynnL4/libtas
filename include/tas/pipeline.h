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
 * @brief Allocate ring buffers for all operations
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_pipeline_alloc(struct tas_pipeline *pipeline);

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
 * @param output_size Input/output size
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
 * until the next call to this function.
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
 * @brief Reset pipeline performance statistics
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_pipeline_reset_stats(struct tas_pipeline *pipeline);

#endif /* TAS_PIPELINE_H */
