/**
 * @file config.h
 * @brief Compile-time configuration for libtas
 *
 * Maps Kconfig CONFIG_LIBTAS_* defines to TAS_CONFIG_* namespace.
 * Default values are provided for standalone compilation.
 */

#ifndef TAS_CONFIG_H
#define TAS_CONFIG_H

#define TAS_MIN_RATE 8000
#define TAS_MAX_RATE 192000
#define TAS_MAX_CHANNELS 32
#define TAS_MAX_FRAME_MS 120
#define TAS_MAX_SAMPLES (TAS_MAX_RATE * TAS_MAX_FRAME_MS / 1000)

/* ==========================================================================
 * KCONFIG MAPPINGS
 * ========================================================================== */

#ifdef CONFIG_LIBTAS_SAMPLE_RATE
#define TAS_CONFIG_SAMPLE_RATE CONFIG_LIBTAS_SAMPLE_RATE
#else
#define TAS_CONFIG_SAMPLE_RATE 16000
#endif
#ifdef CONFIG_LIBTAS_FRAME_MS
#define TAS_CONFIG_FRAME_MS CONFIG_LIBTAS_FRAME_MS
#else
#define TAS_CONFIG_FRAME_MS 20
#endif

#ifdef CONFIG_LIBTAS_NS
#define TAS_CONFIG_ENABLE_NS CONFIG_LIBTAS_NS
#else
#define TAS_CONFIG_ENABLE_NS 0
#endif
#ifdef CONFIG_LIBTAS_OPUS
#define TAS_CONFIG_ENABLE_OPUS CONFIG_LIBTAS_OPUS
#else
#define TAS_CONFIG_ENABLE_OPUS 0
#endif
#ifdef CONFIG_LIBTAS_OGG
#define TAS_CONFIG_ENABLE_OGG CONFIG_LIBTAS_OGG
#else
#define TAS_CONFIG_ENABLE_OGG 0
#endif
#ifdef CONFIG_TAS_LOG_LEVEL
#define TAS_LOG_LEVEL CONFIG_TAS_LOG_LEVEL
#else
#define TAS_LOG_LEVEL 2  /* 0=error, 1=warning, 2=info, 3=debug */
#endif

#endif /* TAS_CONFIG_H */
