/**
 * @file port.h
 * @brief Platform abstraction interface for libtas
 */

#ifndef TAS_PORT_H
#define TAS_PORT_H

#include <stddef.h>
#include <stdint.h>

/* ==========================================================================
 * PLATFORM ENUMERATION
 * ========================================================================== */

enum tas_platform {
    TAS_PLATFORM_ZEPHYR = 1,
    /* TAS_PLATFORM_POSIX removed - pure Zephyr module */
};

/* ==========================================================================
 * FILE I/O
 * ========================================================================== */

/**
 * @brief File mode enumeration
 */
enum tas_file_mode {
    TAS_FILE_READ = 1,
    TAS_FILE_WRITE = 2,
    TAS_FILE_APPEND = 3,
};

/**
 * @brief Opaque file handle type
 */
typedef struct tas_file tas_file_t;

/* Platform detection */
enum tas_platform tas_get_platform(void);

/* ==========================================================================
 * MEMORY ALLOCATION
 * ========================================================================== */

void *tas_malloc(size_t size);
void tas_free(void *ptr);
void *tas_calloc(size_t nmemb, size_t size);
void *tas_realloc(void *ptr, size_t size);

/* ==========================================================================
 * TIMING
 * ========================================================================== */

/**
 * @brief Get current time in milliseconds
 * @return Current time in milliseconds
 */
uint64_t tas_get_time_ms(void);

/* ==========================================================================
 * FILE I/O FUNCTIONS
 * ========================================================================== */

/**
 * @brief Open a file
 * @param path File path
 * @param mode File mode (read/write/append)
 * @param chunk_size Buffer size for chunked writes (0 for direct write)
 * @param user_data User data pointer
 * @return File handle or NULL on error
 */
tas_file_t *tas_port_file_open(const char *path, enum tas_file_mode mode,
                               size_t chunk_size, void *user_data);

/**
 * @brief Write to file
 * @param file File handle
 * @param data Data to write
 * @param size Number of bytes to write
 * @return Number of bytes written, or negative on error
 */
ssize_t tas_port_file_write(tas_file_t *file, const void *data, size_t size);

/**
 * @brief Read from file
 * @param file File handle
 * @param buffer Buffer to read into
 * @param size Number of bytes to read
 * @return Number of bytes read, or negative on error
 */
ssize_t tas_port_file_read(tas_file_t *file, void *buffer, size_t size);

/**
 * @brief Flush file buffers
 * @param file File handle
 * @return 0 on success, negative on error
 */
int tas_port_file_flush(tas_file_t *file);

/**
 * @brief Close file
 * @param file File handle
 * @return 0 on success, negative on error
 */
int tas_port_file_close(tas_file_t *file);

/* ==========================================================================
 * ATOMICS / THREADING
 * ========================================================================== */

/**
 * @brief Compare-and-swap operation
 * @param ptr Pointer to the value to compare and swap
 * @param expected Expected value
 * @param desired Desired value
 * @return Non-zero if swap occurred, zero otherwise
 */
int tas_cas_int(volatile int *ptr, int expected, int desired);

#endif /* TAS_PORT_H */
