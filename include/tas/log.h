/**
 * @file log.h
 * @brief Logging macros for libtas
 */

#ifndef TAS_LOG_H
#define TAS_LOG_H

#include <tas/config.h>
#ifdef __ZEPHYR__
#include <zephyr/sys/printk.h>
#define TAS_PRINT printk
#else
#include <stdio.h>
#define TAS_PRINT(...) fprintf(stderr, __VA_ARGS__)
#endif

/* ==========================================================================
 * LOG LEVEL MACROS
 * ========================================================================== */

#if TAS_LOG_LEVEL >= 0
#define TAS_LOG_ERROR(...) do { TAS_PRINT("[TAS ERROR] "); TAS_PRINT(__VA_ARGS__); } while (0)
#else
#define TAS_LOG_ERROR(...) do {} while (0)
#endif

#if TAS_LOG_LEVEL >= 1
#define TAS_LOG_WARN(...) do { TAS_PRINT("[TAS WARN] "); TAS_PRINT(__VA_ARGS__); } while (0)
#else
#define TAS_LOG_WARN(...) do {} while (0)
#endif

#if TAS_LOG_LEVEL >= 2
#define TAS_LOG_INFO(...) do { TAS_PRINT("[TAS] "); TAS_PRINT(__VA_ARGS__); } while (0)
#else
#define TAS_LOG_INFO(...) do {} while (0)
#endif

#if TAS_LOG_LEVEL >= 3
#define TAS_LOG_DEBUG(...) do { TAS_PRINT("[TAS DEBUG] "); TAS_PRINT(__VA_ARGS__); } while (0)
#else
#define TAS_LOG_DEBUG(...) do {} while (0)
#endif

/* Memory logging (uses info level) */
#define TAS_LOG_MEM(...) TAS_LOG_INFO("[MEM] " __VA_ARGS__)

#endif /* TAS_LOG_H */
