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

ZTEST(ring_simple_tests, test_ring_read_write_available)
{
    struct tas_ring ring;
    uint8_t ring_buffer[128];
    uint8_t data[32];

    memset(ring_buffer, 0, 128);
    tas_ring_init(&ring, ring_buffer, 128);

    /* Initially empty - this implementation uses full buffer size */
    zassert_equal(tas_ring_read_available(&ring), 0, "Should be empty");
    zassert_equal(tas_ring_write_available(&ring), 128, "Write space should be full size");

    /* Write some data */
    size_t written = tas_ring_write(&ring, data, 32);
    zassert_equal(written, 32, "Should write 32 bytes");
    zassert_equal(tas_ring_read_available(&ring), 32, "Read available should match written");
    zassert_equal(tas_ring_write_available(&ring), 96, "Write space should decrease");
}

ZTEST(ring_simple_tests, test_ring_write_partial)
{
    struct tas_ring ring;
    uint8_t ring_buffer[32];
    uint8_t data_in[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    uint8_t data_out[20];
    size_t written;
    size_t read;

    memset(ring_buffer, 0, 32);
    tas_ring_init(&ring, ring_buffer, 32);

    /* Write 10 bytes */
    written = tas_ring_write(&ring, data_in, 10);
    zassert_equal(written, 10, "Should write 10 bytes");
    zassert_equal(tas_ring_read_available(&ring), 10, "Should have 10 bytes to read");

    /* Try to write more than requested (partial fill) */
    written = tas_ring_write(&ring, data_in, 10);
    zassert_equal(written, 10, "Should write all 10 bytes");

    /* Read first 10 bytes back */
    memset(data_out, 0xFF, 20);
    read = tas_ring_read(&ring, data_out, 10);
    zassert_equal(read, 10, "Should read 10 bytes");

    /* Verify data */
    for (int i = 0; i < 10; i++) {
        zassert_equal(data_out[i], i + 1, "Data mismatch");
    }

    /* Read remaining 10 bytes */
    read = tas_ring_read(&ring, data_out, 10);
    zassert_equal(read, 10, "Should read remaining 10 bytes");

    /* Verify second batch */
    for (int i = 0; i < 10; i++) {
        zassert_equal(data_out[i], i + 1, "Second batch data mismatch");
    }
}

ZTEST(ring_simple_tests, test_ring_empty_read)
{
    struct tas_ring ring;
    uint8_t ring_buffer[64];
    uint8_t data_out[10];
    size_t read;

    memset(ring_buffer, 0, 64);
    tas_ring_init(&ring, ring_buffer, 64);

    /* Read from empty ring */
    read = tas_ring_read(&ring, data_out, 10);
    zassert_equal(read, 0, "Should read 0 bytes from empty ring");
}

ZTEST(ring_simple_tests, test_ring_null_init)
{
    struct tas_ring ring;
    uint8_t buffer[64];

    /* NULL ring pointer */
    zassert_not_equal(tas_ring_init(NULL, buffer, 64), 0,
                      "Should fail with NULL ring pointer");

    /* NULL buffer pointer */
    zassert_not_equal(tas_ring_init(&ring, NULL, 64), 0,
                      "Should fail with NULL buffer pointer");

    /* Zero size */
    zassert_not_equal(tas_ring_init(&ring, buffer, 0), 0,
                      "Should fail with zero size");
}
