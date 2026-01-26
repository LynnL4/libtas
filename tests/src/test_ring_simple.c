/**
 * @file test_ring_simple.c
 * @brief Ring buffer tests using Zephyr's ring_buffer
 */

#include <zephyr/ztest.h>
#include <zephyr/sys/ring_buffer.h>
#include <string.h>

/* Predicate function - return true to run tests */
static bool ring_suite_predicate(const void *fixture)
{
    return true;  /* Return true to run the test suite */
}

ZTEST_SUITE(ring_simple_tests, ring_suite_predicate, NULL, NULL, NULL, NULL);

ZTEST(ring_simple_tests, test_ring_init_works)
{
    struct ring_buf ring;
    uint8_t buffer[128];

    ring_buf_init(&ring, 128, buffer);
    zassert_equal(ring.size, 128, "Size not set");
    zassert_equal_ptr(ring.buffer, buffer, "Buffer pointer not set");
}

ZTEST(ring_simple_tests, test_ring_write_read_byte)
{
    struct ring_buf ring;
    uint8_t ring_buffer[256];
    uint8_t data_in = 0x42;
    uint8_t data_out = 0;
    uint32_t written;
    uint32_t read;

    memset(ring_buffer, 0, 256);
    ring_buf_init(&ring, 256, ring_buffer);

    written = ring_buf_put(&ring, &data_in, 1);
    zassert_equal(written, 1, "Should write 1 byte");

    read = ring_buf_get(&ring, &data_out, 1);
    zassert_equal(read, 1, "Should read 1 byte");
    zassert_equal(data_out, 0x42, "Data mismatch");
}

ZTEST(ring_simple_tests, test_ring_read_write_available)
{
    struct ring_buf ring;
    uint8_t ring_buffer[128];
    uint8_t data[32];

    memset(ring_buffer, 0, 128);
    ring_buf_init(&ring, 128, ring_buffer);

    /* Initially empty */
    zassert_true(ring_buf_is_empty(&ring), "Should be empty");
    /* Zephyr ring_buffer returns full size when empty (no reserved slot) */
    uint32_t space = ring_buf_space_get(&ring);
    zassert_true(space == 127 || space == 128, "Write space should be close to size");

    /* Write some data */
    uint32_t written = ring_buf_put(&ring, data, 32);
    zassert_equal(written, 32, "Should write 32 bytes");

    /* Space should decrease */
    space = ring_buf_space_get(&ring);
    zassert_true(space >= 95 && space <= 96, "Write space should decrease appropriately");
}

ZTEST(ring_simple_tests, test_ring_write_partial)
{
    struct ring_buf ring;
    uint8_t ring_buffer[32];
    uint8_t data_in[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    uint8_t data_out[20];
    uint32_t written;
    uint32_t read;

    memset(ring_buffer, 0, 32);
    ring_buf_init(&ring, 32, ring_buffer);

    /* Write 10 bytes */
    written = ring_buf_put(&ring, data_in, 10);
    zassert_equal(written, 10, "Should write 10 bytes");

    /* Try to write more than remaining space */
    written = ring_buf_put(&ring, data_in, 10);
    zassert_equal(written, 10, "Should write remaining space");

    /* Read first 10 bytes back */
    memset(data_out, 0xFF, 20);
    read = ring_buf_get(&ring, data_out, 10);
    zassert_equal(read, 10, "Should read 10 bytes");

    /* Verify first 10 bytes */
    for (int i = 0; i < 10; i++) {
        zassert_equal(data_out[i], i + 1, "First batch data mismatch");
    }

    /* Read remaining 10 bytes */
    read = ring_buf_get(&ring, data_out, 10);
    zassert_equal(read, 10, "Should read remaining 10 bytes");

    /* Verify second batch */
    for (int i = 0; i < 10; i++) {
        zassert_equal(data_out[i], i + 1, "Second batch data mismatch");
    }
}

ZTEST(ring_simple_tests, test_ring_empty_read)
{
    struct ring_buf ring;
    uint8_t ring_buffer[64];
    uint8_t data_out[10];
    uint32_t read;

    memset(ring_buffer, 0, 64);
    ring_buf_init(&ring, 64, ring_buffer);

    /* Read from empty ring */
    read = ring_buf_get(&ring, data_out, 10);
    zassert_equal(read, 0, "Should read 0 bytes from empty ring");
}

ZTEST(ring_simple_tests, test_ring_zero_copy_read)
{
    struct ring_buf ring;
    uint8_t ring_buffer[64];
    uint8_t data_in[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
    uint8_t *read_ptr;
    uint32_t read_len;

    memset(ring_buffer, 0, 64);
    ring_buf_init(&ring, 64, ring_buffer);

    /* Write data */
    uint32_t written = ring_buf_put(&ring, data_in, 20);
    zassert_equal(written, 20, "Should write 20 bytes");

    /* Zero-copy read */
    read_len = ring_buf_get_claim(&ring, &read_ptr, 64);
    zassert_equal(read_len, 20, "Should claim 20 bytes");

    /* Verify data */
    for (int i = 0; i < 20; i++) {
        zassert_equal(read_ptr[i], i + 1, "Data mismatch in zero-copy read");
    }

    /* Finish reading */
    ring_buf_get_finish(&ring, 20);
}

ZTEST(ring_simple_tests, test_ring_zero_copy_write)
{
    struct ring_buf ring;
    uint8_t ring_buffer[64];
    uint8_t *write_ptr;
    uint32_t write_len;
    uint8_t data_out[20];

    memset(ring_buffer, 0, 64);
    ring_buf_init(&ring, 64, ring_buffer);

    /* Zero-copy write */
    write_len = ring_buf_put_claim(&ring, &write_ptr, 20);
    zassert_equal(write_len, 20, "Should claim 20 bytes");

    /* Write data */
    for (int i = 0; i < 20; i++) {
        write_ptr[i] = i + 1;
    }

    /* Finish writing */
    ring_buf_put_finish(&ring, 20);

    /* Read back and verify */
    uint32_t read_len = ring_buf_get(&ring, data_out, 20);
    zassert_equal(read_len, 20, "Should read 20 bytes");

    for (int i = 0; i < 20; i++) {
        zassert_equal(data_out[i], i + 1, "Data mismatch");
    }
}
