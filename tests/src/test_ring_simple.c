/**
 * @file test_ring_simple.c
 * @brief Simple ring buffer test for libtas
 */

#include <zephyr/ztest.h>
#include <tas/ring.h>
#include <string.h>

/* Predicate function - return true to run tests */
static bool ring_suite_predicate(const void *fixture)
{
    return true;  /* Return true to run the test suite */
}

ZTEST_SUITE(ring_simple_tests, ring_suite_predicate, NULL, NULL, NULL, NULL);

ZTEST(ring_simple_tests, test_ring_init_works)
{
    struct tas_ring ring;
    uint8_t buffer[128];

    zassert_equal(tas_ring_init(&ring, buffer, 128), 0,
                  "Failed to init ring buffer");
    zassert_equal_ptr(ring.buffer, buffer, "Buffer pointer not set");
    zassert_equal(ring.size, 128, "Size not set");
}

ZTEST(ring_simple_tests, test_ring_write_read_byte)
{
    struct tas_ring ring;
    uint8_t ring_buffer[256];
    uint8_t data_in = 0x42;
    uint8_t data_out = 0;
    size_t written;
    size_t read;

    memset(ring_buffer, 0, 256);
    tas_ring_init(&ring, ring_buffer, 256);

    written = tas_ring_write(&ring, &data_in, 1);
    zassert_equal(written, 1, "Should write 1 byte");

    read = tas_ring_read(&ring, &data_out, 1);
    zassert_equal(read, 1, "Should read 1 byte");
    zassert_equal(data_out, 0x42, "Data mismatch");
}
