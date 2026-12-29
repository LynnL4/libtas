/**
 * @file operation.h
 * @brief Operation API for libtas
 *
 * Defines operation types and functions to add operations to the pipeline.
 */

#ifndef TAS_OPERATION_H
#define TAS_OPERATION_H

#include <tas/types.h>

#include <tas/dsp.h>

/* Interleaved PCM16, 1..32 channels, 8..192 kHz, up to 120 ms.
 * The node copies its options and matrix. NULL selects the default mix.
 * Nonzero max_lag enables delay estimation only for stereo to mono. */
struct tas_remix_config {
    const int16_t *matrix_q14; /* [output][input], unity = 16384 */
    size_t matrix_len; /* number of coefficients */
    int max_lag;   /* 0 disables estimation, 1..8 samples in either direction */
};
/* Convert sample representation without changing rate or channels. */
int tas_add_convert(struct tas_pipeline *p, uint32_t fourcc);
int tas_add_remix(struct tas_pipeline *p, int outputs, const struct tas_remix_config *cfg);
int tas_add_highpass(struct tas_pipeline *p, int cutoff_hz);
int tas_add_agc(struct tas_pipeline *p, int target, int gate, int max_gain_q8);
int tas_add_limiter(struct tas_pipeline *p);
int tas_add_volume(struct tas_pipeline *p, int gain_q8);
/* Update the first volume node between frames. 256 is unity. */
int tas_volume_set(struct tas_pipeline *p, int gain_q8);
int tas_add_vad(struct tas_pipeline *p, int threshold, int hangover_ms);
/* Snapshot of the first energy detector. The audio stream passes unchanged. */
int tas_vad_get(const struct tas_pipeline *p, struct tas_vad *result);

enum tas_op_type {
    TAS_OP_SOURCE = 0,
    TAS_OP_SINK = 1,
    TAS_OP_NS = 2,
    TAS_OP_DEREVERB = 3,
    TAS_OP_AGC = 4,
    TAS_OP_RESAMPLE = 5,
    TAS_OP_VOLUME = 6,
    TAS_OP_VAD = 7,
    TAS_OP_OPUS_ENC = 8,
    TAS_OP_OPUS_DEC = 9,
    TAS_OP_OGG_MUX = 10,
    TAS_OP_OGG_DEMUX = 11,
    TAS_OP_REMIX = 12,
    TAS_OP_HIGHPASS = 13,
    TAS_OP_LIMITER = 14,
    TAS_OP_CONVERT = 15,
};

/* ==========================================================================
 * OPERATION ADDITION FUNCTIONS
 * ========================================================================== */

/**
 * @brief Add source operation to pipeline
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_add_source(struct tas_pipeline *pipeline);

/**
 * @brief Add stream source operation to pipeline
 * @param pipeline Pipeline structure
 * @param config Source configuration
 * @return 0 on success, negative on error
 */
int tas_add_stream_source(struct tas_pipeline *pipeline,
                          const struct tas_source_config *config);

/**
 * @brief Add sink operation to pipeline
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_add_sink(struct tas_pipeline *pipeline);

/**
 * @brief Add stream sink operation to pipeline
 * @param pipeline Pipeline structure
 * @param config Sink configuration
 * @param path Output file path
 * @return 0 on success, negative on error
 */
int tas_add_stream_sink(struct tas_pipeline *pipeline,
                        const struct tas_sink_config *config,
                        const char *path);

/**
 * @brief Add noise suppression operation to pipeline
 * @param pipeline Pipeline structure
 * @param quality Enable denoise when positive (0..15)
 * @param max_noise Suppression limit in dB (e.g. -12 or 12)
 * @return 0 on success, negative on error
 */
int tas_add_ns(struct tas_pipeline *pipeline, int quality, int max_noise);

/**
 * @brief Add Opus encoder operation to pipeline
 * @param pipeline Pipeline structure
 * @param bitrate Target bitrate in bps (0 for default)
 * @return 0 on success, negative on error
 */
int tas_add_opus_enc(struct tas_pipeline *pipeline, int bitrate);

/**
 * @brief Add resample operation to pipeline
 * @param pipeline Pipeline structure
 * @param target_rate Target sample rate in Hz
 * @return 0 on success, negative on error
 */
int tas_add_resample(struct tas_pipeline *pipeline, int target_rate);

/**
 * @brief Add Ogg muxer operation to pipeline
 * @param pipeline Pipeline structure
 * @return 0 on success, negative on error
 */
int tas_add_ogg_mux(struct tas_pipeline *pipeline);

/* ==========================================================================
 * NOISE SUPPRESSION CONTROL FUNCTIONS
 * ========================================================================== */

/**
 * @brief Configure the SpeexDSP backend AGC if supported. Use tas_add_agc for independent gain control.
 * @param pipeline Pipeline structure
 * @param enable Enable (1) or disable (0)
 * @param target_level Positive target attenuation in dB below full scale (1..60)
 * @param max_gain Maximum gain in dB
 * @return 0 on success, negative on error
 */
int tas_ns_set_agc(struct tas_pipeline *pipeline, int enable, int target_level, int max_gain);

/**
 * @brief Configure VAD (Voice Activity Detection)
 * @param pipeline Pipeline structure
 * @param enable Enable (1) or disable (0)
 * @param probability Probability threshold
 * @return 0 on success, negative on error
 */
int tas_ns_set_vad(struct tas_pipeline *pipeline, int enable, int probability);

/**
 * @brief Configure dereverb
 * @param pipeline Pipeline structure
 * @param enable Enable (1) or disable (0)
 * @param level Dereverb level
 * @param decay Decay time
 * @return 0 on success, negative on error
 */
int tas_ns_set_dereverb(struct tas_pipeline *pipeline, int enable, int level, int decay);

/* ==========================================================================
 * OPUS ENCODER CONTROL FUNCTIONS
 * ========================================================================== */

/**
 * @brief Set Opus encoder bitrate
 * @param pipeline Pipeline structure
 * @param bitrate Bitrate in bps
 * @return 0 on success, negative on error
 */
int tas_opus_enc_set_bitrate(struct tas_pipeline *pipeline, int bitrate);

/**
 * @brief Set Opus encoder complexity
 * @param pipeline Pipeline structure
 * @param complexity Complexity (0-10)
 * @return 0 on success, negative on error
 */
int tas_opus_enc_set_complexity(struct tas_pipeline *pipeline, int complexity);

/**
 * @brief Set Opus encoder maximum bandwidth
 * @param pipeline Pipeline structure
 * @param bandwidth Bandwidth setting
 * @return 0 on success, negative on error
 */
int tas_opus_enc_set_max_bandwidth(struct tas_pipeline *pipeline, int bandwidth);

/**
 * @brief Set Opus encoder VBR (Variable Bit Rate)
 * @param pipeline Pipeline structure
 * @param enable Enable (1) or disable (0)
 * @return 0 on success, negative on error
 */
int tas_opus_enc_set_vbr(struct tas_pipeline *pipeline, int enable);

/* ==========================================================================
 * OGG MUXER CONTROL FUNCTIONS
 * ========================================================================== */

/**
 * @brief Finalize Ogg stream (write EOS page)
 * @param pipeline Pipeline structure
 * @param output Output buffer
 * @param output_size Capacity on entry and bytes written on success. Provide at least
 * 1308 bytes for a pipeline with an encoder. Use a separate output buffer.
 * @return 0 on success, negative on error
 */
int tas_ogg_finalize(struct tas_pipeline *pipeline,
                     uint8_t *output, size_t *output_size);

#endif /* TAS_OPERATION_H */
