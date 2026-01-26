/**
 * @file log.h
 * @brief Logging macros for libtas
 */

#ifndef TAS_LOG_H
#define TAS_LOG_H

#include <tas/config.h>
#include <zephyr/sys/printk.h>

/* ==========================================================================
 * LOG LEVEL MACROS
 * ========================================================================== */

#if TAS_LOG_LEVEL >= 0
#define TAS_LOG_ERROR(fmt, ...) printk("[TAS ERROR] " fmt, ##__VA_ARGS__)
#else
#define TAS_LOG_ERROR(fmt, ...) do {} while (0)
#endif

#if TAS_LOG_LEVEL >= 1
#define TAS_LOG_WARN(fmt, ...) printk("[TAS WARN] " fmt, ##__VA_ARGS__)
#else
#define TAS_LOG_WARN(fmt, ...) do {} while (0)
#endif

#if TAS_LOG_LEVEL >= 2
#define TAS_LOG_INFO(fmt, ...) printk("[TAS] " fmt, ##__VA_ARGS__)
#else
#define TAS_LOG_INFO(fmt, ...) do {} while (0)
#endif

#if TAS_LOG_LEVEL >= 3
#define TAS_LOG_DEBUG(fmt, ...) printk("[TAS DEBUG] " fmt, ##__VA_ARGS__)
#else
#define TAS_LOG_DEBUG(fmt, ...) do {} while (0)
#endif

/* Memory logging (uses info level) */
#define TAS_LOG_MEM(fmt, ...) TAS_LOG_INFO("[MEM] " fmt, ##__VA_ARGS__)

#endif /* TAS_LOG_H */
