/**
 * @file test_ring.c
 * @brief Ring buffer unit tests for Zephyr
 *
 * Run with: west build -b native_posix tests/test_ring -t run
 */

#include <zephyr/ztest.h>
#include <zephyr/kernel.h>
#include <tas/ring.h>

#define TEST_BUFFER_SIZE 256
static uint8_t test_buffer[TEST_BUFFER_SIZE];
static struct tas_ring ring;

/* Setup: initialize ring buffer */
static void ring_setup(void)
{
    zassert_equal(tas_ring_init(&ring, test_buffer, TEST_BUFFER_SIZE), 0,
                  "Failed to initialize ring buffer");
}

/* Test: Initial state */
static void test_ring_initial_state(void)
{
    zassert_equal(tas_ring_read_available(&ring), 0,
                  "Initial read available should be 0");
    zassert_equal(tas_ring_write_available(&ring), TEST_BUFFER_SIZE,
                  "Initial write available should be buffer size");
}

/* Test: Single write and read */
static void test_ring_single_write_read(void)
{
    const uint8_t write_data[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t read_data[4];

    /* Write */
    size_t written = tas_ring_write(&ring, write_data, sizeof(write_data));
    zassert_equal(written, sizeof(write_data),
                  "Should write 4 bytes");
    zassert_equal(tas_ring_read_available(&ring), sizeof(write_data),
                  "Read available should be 4");

    /* Read */
    size_t read_count = tas_ring_read(&ring, read_data, sizeof(read_data));
    zassert_equal(read_count, sizeof(read_data),
                  "Should read 4 bytes");
    zassert_mem_equal(read_data, write_data, sizeof(write_data),
                     "Read data should match written data");
    zassert_equal(tas_ring_read_available(&ring), 0,
                  "Read available should be 0 after reading all");
}

/* Test: Multiple writes and reads */
static void test_ring_multiple_operations(void)
{
    uint8_t write_buf[64];
    uint8_t read_buf[64];
    int i;

    /* Fill buffer with pattern */
    for (i = 0; i < 64; i++) {
        write_buf[i] = i;
    }

    /* Write multiple chunks */
    for (i = 0; i < 4; i++) {
        size_t written = tas_ring_write(&ring, write_buf, 64);
        zassert_equal(written, 64, "Write %d should succeed", i);
    }

    /* Read back */
    for (i = 0; i < 4; i++) {
        size_t read_count = tas_ring_read(&ring, read_buf, 64);
        zassert_equal(read_count, 64, "Read %d should succeed", i);
        zassert_mem_equal(read_buf, write_buf, 64, "Data should match");
    }
}

/* Test: Wrap-around behavior */
static void test_ring_wrap_around(void)
{
    uint8_t write_buf[128];
    uint8_t read_buf[128];
    size_t i;

    /* Fill write buffer with pattern */
    for (i = 0; i < sizeof(write_buf); i++) {
        write_buf[i] = i;
    }

    /* Write to near end */
    tas_ring_write(&ring, write_buf, 200);
    tas_ring_read(&ring, read_buf, 100);

    /* This should wrap around */
    size_t written = tas_ring_write(&ring, write_buf, 100);
    zassert_equal(written, 100, "Wrap-around write should succeed");

    /* Read and verify */
    tas_ring_read(&ring, read_buf, 150);
    zassert_equal(read_buf[0], 100, "Should continue from offset 100");
}

/* Test: Full buffer */
static void test_ring_full_buffer(void)
{
    uint8_t write_buf[TEST_BUFFER_SIZE];
    uint8_t read_buf[TEST_BUFFER_SIZE];

    /* Fill entire buffer */
    size_t written = tas_ring_write(&ring, write_buf, TEST_BUFFER_SIZE);
    zassert_equal(written, TEST_BUFFER_SIZE, "Should fill buffer");

    /* Buffer should be full */
    zassert_equal(tas_ring_write_available(&ring), 0,
                  "Write available should be 0 when full");

    /* Read some to make space */
    size_t read_count = tas_ring_read(&ring, read_buf, 100);
    zassert_equal(read_count, 100, "Should read 100 bytes");

    /* Now can write more */
    written = tas_ring_write(&ring, write_buf, 150);
    zassert_equal(written, 150, "Should write 150 bytes after making space");
}

/* Test: Empty buffer read */
static void test_ring_empty_read(void)
{
    uint8_t read_buf[10];

    size_t read_count = tas_ring_read(&ring, read_buf, sizeof(read_buf));
    zassert_equal(read_count, 0, "Reading from empty buffer should return 0");
}

/* Test: Zero-copy read pointer */
static void test_ring_read_ptr(void)
{
    const uint8_t write_data[] = {0xAA, 0xBB, 0xCC, 0xDD};

    tas_ring_write(&ring, write_data, sizeof(write_data));

    const uint8_t *ptr = tas_ring_read_ptr(&ring);
    zassert_not_null(ptr, "Read pointer should not be NULL");
    zassert_equal(ptr[0], 0xAA, "First byte should match");
    zassert_equal(ptr[1], 0xBB, "Second byte should match");

    /* Advance and verify */
    tas_ring_read_advance(&ring, 2);
    ptr = tas_ring_read_ptr(&ring);
    zassert_equal(ptr[0], 0xCC, "After advance, should point to third byte");
}

/* Test suite */
void test_main(void)
{
    ztest_test_suite(ring_buffer_tests,
                     ztest_unit_test_setup_teardown(test_ring_initial_state,
                                                     ring_setup, NULL),
                     ztest_unit_test_setup_teardown(test_ring_single_write_read,
                                                     ring_setup, NULL),
                     ztest_unit_test_setup_teardown(test_ring_multiple_operations,
                                                     ring_setup, NULL),
                     ztest_unit_test_setup_teardown(test_ring_wrap_around,
                                                     ring_setup, NULL),
                     ztest_unit_test_setup_teardown(test_ring_full_buffer,
                                                     ring_setup, NULL),
                     ztest_unit_test_setup_teardown(test_ring_empty_read,
                                                     ring_setup, NULL),
                     ztest_unit_test_setup_teardown(test_ring_read_ptr,
                                                     ring_setup, NULL));

    ztest_run_test_suite(ring_buffer_tests);
}
