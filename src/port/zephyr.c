/**
 * @file zephyr.c
 * @brief Zephyr platform implementation for libtas
 *
 * Copyright (c) 2025 microdsp project
 */

#include <tas/port.h>
#include <tas/log.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/random/rand32.h>
#include <string.h>

/* Platform detection */
enum tas_platform tas_get_platform(void)
{
    return TAS_PLATFORM_ZEPHYR;
}

/* ==========================================================================
 * MEMORY ALLOCATION
 * ==========================================================================

void *tas_malloc(size_t size)
{
    return k_malloc(size);
}

void tas_free(void *ptr)
{
    k_free(ptr);
}

void *tas_calloc(size_t nmemb, size_t size)
{
    return k_calloc(nmemb, size);
}

void *tas_realloc(void *ptr, size_t size)
{
    /* Zephyr doesn't have realloc, implement manually */
    void *new_ptr;

    if (size == 0) {
        k_free(ptr);
        return NULL;
    }

    if (ptr == NULL) {
        return k_malloc(size);
    }

    new_ptr = k_malloc(size);
    if (new_ptr != NULL) {
        /* TODO: Need to know old size to copy correctly */
        /* For now, this is a limitation */
        k_free(ptr);
    }

    return new_ptr;
}

/* ==========================================================================
 * TIMING
 * ==========================================================================

uint64_t tas_get_time_ms(void)
{
    return k_uptime_get();
}

/* ==========================================================================
 * FILE I/O
 * ==========================================================================

/**
 * @brief Internal file structure for Zephyr
 */
struct tas_file {
    struct fs_file_t zfp;          /* Zephyr file handle */
    enum tas_file_mode mode;        /* Open mode */
    size_t chunk_size;              /* Buffer size for chunked writes */
    uint8_t *buffer;                /* Write buffer */
    size_t buffer_pos;              /* Current position in buffer */
    char path[64];                  /* File path */
    void *user_data;                /* User data */
};

static struct fs_file_t *get_zephyr_fp(struct tas_file *file)
{
    return &file->zfp;
}

tas_file_t *tas_port_file_open(const char *path, enum tas_file_mode mode,
                               size_t chunk_size, void *user_data)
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
    file->user_data = user_data;
    strncpy(file->path, path, sizeof(file->path) - 1);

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

ssize_t tas_port_file_write(tas_file_t *file, const void *data, size_t size)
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
                    return written;  /* Error */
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

ssize_t tas_port_file_read(tas_file_t *file, void *buffer, size_t size)
{
    if (!file || !buffer) {
        return -1;
    }

    return fs_read(get_zephyr_fp(file), buffer, size);
}

int tas_port_file_flush(tas_file_t *file)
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

int tas_port_file_close(tas_file_t *file)
{
    int ret = 0;

    if (!file) {
        return 0;
    }

    /* Flush any buffered data */
    tas_port_file_flush(file);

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

/* ==========================================================================
 * ATOMICS / THREADING
 * ==========================================================================

int tas_cas_int(volatile int *ptr, int expected, int desired)
{
    return atomic_cas((atomic_t *)ptr, &expected, desired);
}
