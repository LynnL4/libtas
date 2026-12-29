/**
 * @file formats.h
 * @brief Audio format utilities for libtas
 */

#ifndef TAS_FORMATS_H
#define TAS_FORMATS_H

#include <tas/types.h>
#include <tas/config.h>

/* Per-channel sample capacity, zero for invalid or fractional blocks. */
size_t tas_format_frame_samples(const struct tas_format *fmt);
#include <stddef.h>

/* ==========================================================================
 * FORMAT FUNCTIONS
 * ========================================================================== */

/**
 * @brief Get format name from FOURCC
 * @param fourcc Format identifier
 * @return Format name string
 */
const char *tas_format_name(uint32_t fourcc);

/**
 * @brief Calculate frame size in bytes
 * @param fmt Audio format
 * @return Frame size in bytes
 */
size_t tas_format_frame_size(const struct tas_format *fmt);

/**
 * @brief Get bytes per sample for a format
 * @param fourcc Format identifier
 * @return Bytes per sample (0 for variable bitrate formats)
 */
size_t tas_format_bytes_per_sample(uint32_t fourcc);

/**
 * @brief Validate audio format
 * @param fmt Audio format to validate
 * @return 1 if valid, 0 if invalid
 */
int tas_format_validate(const struct tas_format *fmt);

#endif /* TAS_FORMATS_H */
