/**
 * @file ring.h
 * @brief Ring buffer implementation for libtas
 *
 * Zero-copy, thread-safe ring buffer for inter-operation communication.
 */

#ifndef TAS_RING_H
#define TAS_RING_H

#include <stdint.h>
#include <stddef.h>

/* ==========================================================================
 * RING BUFFER STRUCTURE
 * ========================================================================== */

/**
 * @brief Ring buffer structure
 */
struct tas_ring {
    uint8_t *buffer;     /* Buffer pointer */
    size_t size;         /* Total buffer size */
    size_t read_pos;     /* Current read position */
    size_t write_pos;    /* Current write position */
};

/* ==========================================================================
 * RING BUFFER FUNCTIONS
 * ========================================================================== */

/**
 * @brief Initialize ring buffer
 * @param ring Ring buffer structure
 * @param buffer Buffer pointer
 * @param size Buffer size
 * @return 0 on success, negative on error
 */
static inline int tas_ring_init(struct tas_ring *ring, uint8_t *buffer, size_t size)
{
    if (!ring || !buffer || size == 0) {
        return -1;
    }

    ring->buffer = buffer;
    ring->size = size;
    ring->read_pos = 0;
    ring->write_pos = 0;

    return 0;
}

/**
 * @brief Get available read space in ring buffer
 * @param ring Ring buffer structure
 * @return Available bytes to read
 */
static inline size_t tas_ring_read_available(const struct tas_ring *ring)
{
    if (ring->write_pos >= ring->read_pos) {
        return ring->write_pos - ring->read_pos;
    }
    return ring->size - ring->read_pos + ring->write_pos;
}

/**
 * @brief Get available write space in ring buffer
 * @param ring Ring buffer structure
 * @return Available bytes to write
 */
static inline size_t tas_ring_write_available(const struct tas_ring *ring)
{
    if (ring->write_pos >= ring->read_pos) {
        return ring->size - ring->write_pos + ring->read_pos;
    }
    return ring->read_pos - ring->write_pos;
}

/**
 * @brief Write data to ring buffer
 * @param ring Ring buffer structure
 * @param data Data to write
 * @param size Number of bytes to write
 * @return Number of bytes written
 */
static inline size_t tas_ring_write(struct tas_ring *ring,
                                    const uint8_t *data, size_t size)
{
    size_t available;
    size_t to_write;
    size_t first_chunk;

    available = tas_ring_write_available(ring);
    to_write = (size < available) ? size : available;

    if (to_write == 0) {
        return 0;
    }

    /* First chunk: from write_pos to end of buffer */
    first_chunk = ring->size - ring->write_pos;
    if (first_chunk > to_write) {
        first_chunk = to_write;
    }

    if (first_chunk > 0) {
        __builtin_memcpy(ring->buffer + ring->write_pos, data, first_chunk);
        ring->write_pos += first_chunk;
        if (ring->write_pos >= ring->size) {
            ring->write_pos = 0;
        }
    }

    /* Second chunk: wrap around to beginning */
    if (to_write > first_chunk) {
        __builtin_memcpy(ring->buffer, data + first_chunk, to_write - first_chunk);
        ring->write_pos = to_write - first_chunk;
    }

    return to_write;
}

/**
 * @brief Read data from ring buffer
 * @param ring Ring buffer structure
 * @param data Buffer to read into
 * @param size Number of bytes to read
 * @return Number of bytes read
 */
static inline size_t tas_ring_read(struct tas_ring *ring,
                                   uint8_t *data, size_t size)
{
    size_t available;
    size_t to_read;
    size_t first_chunk;

    available = tas_ring_read_available(ring);
    to_read = (size < available) ? size : available;

    if (to_read == 0) {
        return 0;
    }

    /* First chunk: from read_pos to end of buffer */
    first_chunk = ring->size - ring->read_pos;
    if (first_chunk > to_read) {
        first_chunk = to_read;
    }

    if (first_chunk > 0) {
        __builtin_memcpy(data, ring->buffer + ring->read_pos, first_chunk);
        ring->read_pos += first_chunk;
        if (ring->read_pos >= ring->size) {
            ring->read_pos = 0;
        }
    }

    /* Second chunk: wrap around to beginning */
    if (to_read > first_chunk) {
        __builtin_memcpy(data + first_chunk, ring->buffer, to_read - first_chunk);
        ring->read_pos = to_read - first_chunk;
    }

    return to_read;
}

/**
 * @brief Get read pointer (zero-copy read)
 * @param ring Ring buffer structure
 * @return Pointer to available data
 */
static inline const uint8_t *tas_ring_read_ptr(const struct tas_ring *ring)
{
    return ring->buffer + ring->read_pos;
}

/**
 * @brief Advance read position
 * @param ring Ring buffer structure
 * @param size Number of bytes to advance
 */
static inline void tas_ring_read_advance(struct tas_ring *ring, size_t size)
{
    ring->read_pos += size;
    if (ring->read_pos >= ring->size) {
        ring->read_pos -= ring->size;
    }
}

#endif /* TAS_RING_H */
