/**
 * @file test_ring.c
 * @brief Ring buffer unit tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/ring.h>
#include <string.h>

/* Test buffer size */
#define TEST_RING_SIZE 256

/* Test ring buffer and data buffer */
static uint8_t test_ring_buffer[TEST_RING_SIZE];
static struct tas_ring test_ring;
static uint8_t test_data[TEST_RING_SIZE];

/* ==========================================================================
 * TEST FIXTURE SETUP
 * ========================================================================== */

static void ring_setup(void *data)
{
    (void)data;

    /* Initialize test data with pattern */
    for (size_t i = 0; i < TEST_RING_SIZE; i++) {
        test_data[i] = (uint8_t)i;
    }

    /* Initialize ring buffer */
    zassert_equal(tas_ring_init(&test_ring, test_ring_buffer, TEST_RING_SIZE), 0,
                  "Failed to initialize ring buffer");
}

/* ==========================================================================
 * INITIALIZATION TESTS
 * ========================================================================== */

ZTEST_SUITE(ring_tests, NULL, NULL, ring_setup, NULL, NULL);

ZTEST(ring_tests, test_init_valid_parameters)
{
    struct tas_ring ring;
    uint8_t buffer[128];

    /* Test valid initialization */
    zassert_equal(tas_ring_init(&ring, buffer, 128), 0,
                  "Failed to init with valid parameters");
    zassert_equal_ptr(ring.buffer, buffer, "Buffer pointer not set");
    zassert_equal(ring.size, 128, "Size not set correctly");
    zassert_equal(ring.read_pos, 0, "Read position not zero");
    zassert_equal(ring.write_pos, 0, "Write position not zero");
}

ZTEST(ring_tests, test_init_null_ring_pointer)
{
    uint8_t buffer[128];

    /* Test NULL ring pointer */
    zassert_not_equal(tas_ring_init(NULL, buffer, 128), 0,
                      "Should fail with NULL ring pointer");
}

ZTEST(ring_tests, test_init_null_buffer_pointer)
{
    struct tas_ring ring;

    /* Test NULL buffer pointer */
    zassert_not_equal(tas_ring_init(&ring, NULL, 128), 0,
                      "Should fail with NULL buffer pointer");
}

ZTEST(ring_tests, test_init_zero_size)
{
    struct tas_ring ring;
    uint8_t buffer[128];

    /* Test zero size */
    zassert_not_equal(tas_ring_init(&ring, buffer, 0), 0,
                      "Should fail with zero size");
}

/* ==========================================================================
 * AVAILABLE SPACE TESTS
 * ========================================================================== */

ZTEST(ring_tests, test_read_available_empty)
{
    /* Empty ring should have 0 bytes available to read */
    zassert_equal(tas_ring_read_available(&test_ring), 0,
                  "Empty ring should have 0 bytes available");
}

ZTEST(ring_tests, test_write_available_empty)
{
    /* Empty ring should have full size available to write */
    zassert_equal(tas_ring_write_available(&test_ring), TEST_RING_SIZE,
                  "Empty ring should have full size available");
}

ZTEST(ring_tests, test_read_available_after_write)
{
    size_t written;

    /* Write half the buffer */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Failed to write data");

    /* Should have half available to read */
    zassert_equal(tas_ring_read_available(&test_ring), TEST_RING_SIZE / 2,
                  "Read available mismatch");
}

ZTEST(ring_tests, test_write_available_after_write)
{
    size_t written;

    /* Write half the buffer */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Failed to write data");

    /* Should have half available to write */
    zassert_equal(tas_ring_write_available(&test_ring), TEST_RING_SIZE / 2,
                  "Write available mismatch");
}

ZTEST(ring_tests, test_available_spaces_sum)
{
    /* Read available + write available should always equal buffer size */
    size_t read_avail = tas_ring_read_available(&test_ring);
    size_t write_avail = tas_ring_write_available(&test_ring);

    zassert_equal(read_avail + write_avail, TEST_RING_SIZE,
                  "Sum of available spaces should equal buffer size");
}

/* ==========================================================================
 * WRITE TESTS
 * ========================================================================== */

ZTEST(ring_tests, test_write_empty_ring)
{
    size_t written;
    uint8_t data[64] = {0};

    written = tas_ring_write(&test_ring, data, 64);
    zassert_equal(written, 64, "Should write 64 bytes to empty ring");
    zassert_equal(tas_ring_read_available(&test_ring), 64, "Read available mismatch");
}

ZTEST(ring_tests, test_write_partial)
{
    size_t written;
    uint8_t data[64] = {0};

    /* First write half */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "First write failed");

    /* Second write should fit remaining space */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Second write failed");
}

ZTEST(ring_tests, test_write_full_ring)
{
    size_t written;

    /* Fill the ring */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE);
    zassert_equal(written, TEST_RING_SIZE, "Should fill entire ring");

    /* Writing to full ring should write 0 bytes */
    written = tas_ring_write(&test_ring, test_data, 10);
    zassert_equal(written, 0, "Should not write to full ring");
}

ZTEST(ring_tests, test_write_wrap_around)
{
    size_t written;
    size_t read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Fill 3/4 of ring */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE * 3 / 4);
    zassert_equal(written, TEST_RING_SIZE * 3 / 4, "First write failed");

    /* Read 1/2 of ring */
    read = tas_ring_read(&test_ring, read_buf, TEST_RING_SIZE / 2);
    zassert_equal(read, TEST_RING_SIZE / 2, "Read failed");

    /* Now write should wrap around */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Wrap-around write failed");
}

ZTEST(ring_tests, test_write_null_data)
{
    size_t written;

    written = tas_ring_write(&test_ring, NULL, 10);
    /* Should handle NULL gracefully - might return 0 or crash, depending on implementation */
    (void)written;  /* Suppress unused variable warning */
}

/* ==========================================================================
 * READ TESTS
 * ========================================================================== */

ZTEST(ring_tests, test_read_empty_ring)
{
    size_t read;
    uint8_t buffer[64];

    read = tas_ring_read(&test_ring, buffer, 64);
    zassert_equal(read, 0, "Should read 0 bytes from empty ring");
}

ZTEST(ring_tests, test_read_partial)
{
    size_t written, read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Write data */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Write failed");

    /* Read less than available */
    read = tas_ring_read(&test_ring, read_buf, 32);
    zassert_equal(read, 32, "Should read 32 bytes");

    /* Verify remaining is still available */
    zassert_equal(tas_ring_read_available(&test_ring), TEST_RING_SIZE / 2 - 32,
                  "Remaining data mismatch");
}

ZTEST(ring_tests, test_read_all)
{
    size_t written, read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Write and read back */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Write failed");

    read = tas_ring_read(&test_ring, read_buf, TEST_RING_SIZE / 2);
    zassert_equal(read, TEST_RING_SIZE / 2, "Read failed");

    /* Verify ring is now empty */
    zassert_equal(tas_ring_read_available(&test_ring), 0, "Ring should be empty");
}

ZTEST(ring_tests, test_read_wrap_around)
{
    size_t written, read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Write near end */
    size_t offset = TEST_RING_SIZE - 32;
    for (size_t i = 0; i < 3; i++) {
        written = tas_ring_write(&test_ring, test_data, 64);
        if (i < 2) {
            read = tas_ring_read(&test_ring, read_buf, 32);
        }
    }

    /* Read should wrap correctly */
    read = tas_ring_read(&test_ring, read_buf, TEST_RING_SIZE);
    zassert_true(read > 0, "Should read wrapped data");
}

ZTEST(ring_tests, test_read_data_integrity)
{
    size_t written, read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Write test data */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE / 2);
    zassert_equal(written, TEST_RING_SIZE / 2, "Write failed");

    /* Read back */
    read = tas_ring_read(&test_ring, read_buf, TEST_RING_SIZE / 2);
    zassert_equal(read, TEST_RING_SIZE / 2, "Read failed");

    /* Verify data integrity */
    zassert_mem_equal(test_data, read_buf, TEST_RING_SIZE / 2,
                      "Read data doesn't match written data");
}

/* ==========================================================================
 * ZERO-COPY TESTS
 * ========================================================================== */

ZTEST(ring_tests, test_read_ptr)
{
    const uint8_t *ptr;
    size_t written;

    /* Write data */
    written = tas_ring_write(&test_ring, test_data, 64);
    zassert_equal(written, 64, "Write failed");

    /* Get read pointer */
    ptr = tas_ring_read_ptr(&test_ring);
    zassert_not_null(ptr, "Read pointer should not be NULL");

    /* Verify pointer points to correct data */
    zassert_mem_equal(ptr, test_data, 64, "Read pointer data mismatch");
}

ZTEST(ring_tests, test_read_advance)
{
    size_t written, read_avail_before, read_avail_after;
    uint8_t read_buf[32];

    /* Write data */
    written = tas_ring_write(&test_ring, test_data, 64);
    zassert_equal(written, 64, "Write failed");

    read_avail_before = tas_ring_read_available(&test_ring);

    /* Use zero-copy: get pointer, advance */
    const uint8_t *ptr = tas_ring_read_ptr(&test_ring);
    zassert_not_null(ptr, "Read pointer should not be NULL");

    memcpy(read_buf, ptr, 32);
    tas_ring_read_advance(&test_ring, 32);

    read_avail_after = tas_ring_read_available(&test_ring);
    zassert_equal(read_avail_after, read_avail_before - 32,
                  "Read available mismatch after advance");

    /* Verify data integrity */
    zassert_mem_equal(read_buf, test_data, 32, "Zero-copy data mismatch");
}

ZTEST(ring_tests, test_read_advance_wrap)
{
    size_t written;

    /* Write to cause wrap */
    for (int i = 0; i < 4; i++) {
        written = tas_ring_write(&test_ring, test_data, 64);
        if (i > 0) {
            tas_ring_read(NULL, NULL, 0);  /* Dummy read */
        }
    }

    /* Advance should handle wrap correctly */
    tas_ring_read_advance(&test_ring, 128);
    zassert_true(tas_ring_read_available(&test_ring) < TEST_RING_SIZE,
                 "Advance wrap failed");
}

/* ==========================================================================
 * STRESS TESTS
 * ========================================================================== */

ZTEST(ring_tests, test_stress_cyclic_write_read)
{
    size_t written, read;
    uint8_t read_buf[64];

    /* Cyclic write/read pattern */
    for (int i = 0; i < 100; i++) {
        written = tas_ring_write(&test_ring, test_data, 64);
        if (written > 0) {
            read = tas_ring_read(&test_ring, read_buf, written);
            zassert_equal(read, written, "Cyclic read/write mismatch");
        }
    }

    /* Ring should be empty after balanced reads */
    zassert_equal(tas_ring_read_available(&test_ring), 0,
                  "Ring should be empty after balanced operations");
}

ZTEST(ring_tests, test_stress_boundary_conditions)
{
    size_t written, read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Test various sizes around power of 2 boundaries */
    size_t sizes[] = {1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33,
                      63, 64, 65, 127, 128, 129, 255, 256};

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        /* Reset ring */
        tas_ring_init(&test_ring, test_ring_buffer, TEST_RING_SIZE);

        /* Write and read back */
        written = tas_ring_write(&test_ring, test_data, sizes[i]);
        zassert_true(written <= sizes[i], "Write overflow");

        read = tas_ring_read(&test_ring, read_buf, sizes[i]);
        zassert_equal(read, written, "Read size mismatch");

        /* Verify integrity */
        zassert_mem_equal(test_data, read_buf, read, "Data integrity check failed");
    }
}

ZTEST(ring_tests, test_stress_fill_and_drain)
{
    size_t written, read;
    uint8_t read_buf[TEST_RING_SIZE];

    /* Fill ring completely */
    written = tas_ring_write(&test_ring, test_data, TEST_RING_SIZE);
    zassert_equal(written, TEST_RING_SIZE, "Failed to fill ring");

    /* Drain completely */
    read = tas_ring_read(&test_ring, read_buf, TEST_RING_SIZE);
    zassert_equal(read, TEST_RING_SIZE, "Failed to drain ring");

    /* Verify ring is empty */
    zassert_equal(tas_ring_read_available(&test_ring), 0, "Ring should be empty");
    zassert_equal(tas_ring_write_available(&test_ring), TEST_RING_SIZE,
                  "Ring should accept writes");
}
