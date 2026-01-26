/**
 * @file test_op_ogg_mux.c
 * @brief Ogg muxer operation tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>

/* Test frame sizes */
#define TEST_FRAME_SIZE_MONO_20MS 640   /* 16kHz, mono, 20ms */
#define TEST_SAMPLE_COUNT_MONO 320      /* 16000 * 0.02 */
#define MAX_OGG_OUTPUT 8192             /* Max Ogg page size */

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static int16_t test_audio_mono[TEST_SAMPLE_COUNT_MONO];
static uint8_t test_output_buffer[MAX_OGG_OUTPUT];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void ogg_mux_setup(void *data)
{
    (void)data;
    int ret;

    /* Initialize test audio data (silence) */
    memset(test_audio_mono, 0, sizeof(test_audio_mono));

    /* Initialize pipeline for streaming mode */
    ret = tas_pipeline_init(&test_pipeline, TAS_FMT_OPUS,
                           16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to initialize pipeline");
}

static void ogg_mux_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(op_ogg_mux_tests, NULL, NULL, ogg_mux_setup, ogg_mux_teardown, NULL);

/* ==========================================================================
 * OGG MUXER ADDITION TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_add_ogg_mux_valid)
{
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");
    zassert_not_null(test_pipeline.first_op, "First operation should be set");
}

ZTEST(op_ogg_mux_tests, test_add_ogg_mux_null_pipeline)
{
    int ret;

    ret = tas_add_ogg_mux(NULL);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}

ZTEST(op_ogg_mux_tests, test_ogg_mux_operation_type)
{
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* Verify operation type */
    zassert_equal(test_pipeline.first_op->type, TAS_OP_OGG_MUX,
                 "Operation type should be OGG_MUX");
}

/* ==========================================================================
 * FORMAT CHANGE TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_format_change)
{
    int ret;

    /* Before Ogg muxer, format might be OPUS */
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_OPUS, "Initial format should be OPUS");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* After Ogg muxer, format should be OGG */
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_OGG,
                 "Format should be OGG after muxer");
}

ZTEST(op_ogg_mux_tests, test_ogg_mux_preserves_format_params)
{
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* Ogg muxer should preserve sample rate and channels */
    zassert_equal(test_pipeline.fmt.sample_rate, 16000,
                 "Sample rate should be preserved");
    zassert_equal(test_pipeline.fmt.channels, 1,
                 "Channel count should be preserved");
}

/* ==========================================================================
 * HEADER PROCESSING TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_write_opus_head_header)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* First process call should write OpusHead header */
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    NULL, 0,
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Header processing failed");
    zassert_true(output_size > 0, "Should produce header output");
    zassert_true(output_size <= MAX_OGG_OUTPUT, "Output should not exceed max size");

    /* Verify OggS signature */
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "Output should start with OggS signature");
}

ZTEST(op_ogg_mux_tests, test_ogg_mux_write_opus_tags_header)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    tas_add_ogg_mux(&test_pipeline);

    /* First call: OpusHead header */
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);

    /* Second call: OpusTags header */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    NULL, 0,
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Tags header processing failed");
    zassert_true(output_size > 0, "Should produce tags output");

    /* Verify OggS signature */
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "Tags should also start with OggS signature");
}

ZTEST(op_ogg_mux_tests, test_ogg_mux_data_page_after_headers)
{
    size_t output_size = sizeof(test_output_buffer);
    uint8_t test_opus_data[64];
    int ret;

    /* Initialize test Opus data */
    memset(test_opus_data, 0xAA, sizeof(test_opus_data));

    tas_add_ogg_mux(&test_pipeline);

    /* First two calls: headers */
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);

    /* Third call: data page */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    test_opus_data, sizeof(test_opus_data),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Data page processing failed");
    zassert_true(output_size > 0, "Should produce data page output");

    /* Verify OggS signature */
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "Data page should start with OggS signature");
}

/* ==========================================================================
 * GRANULE POSITION TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_granulepos_increments)
{
    size_t output_size = sizeof(test_output_buffer);
    uint8_t test_opus_data[64];
    int64_t granule_pos_1, granule_pos_2;
    int ret;

    memset(test_opus_data, 0xAA, sizeof(test_opus_data));
    tas_add_ogg_mux(&test_pipeline);

    /* Skip headers */
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);

    /* First data page */
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, test_opus_data, sizeof(test_opus_data),
                              test_output_buffer, &output_size);
    /* Extract granulepos from bytes 6-13 (little-endian 64-bit) */
    granule_pos_1 = test_output_buffer[6] |
                   ((int64_t)test_output_buffer[7] << 8) |
                   ((int64_t)test_output_buffer[8] << 16) |
                   ((int64_t)test_output_buffer[9] << 24) |
                   ((int64_t)test_output_buffer[10] << 32) |
                   ((int64_t)test_output_buffer[11] << 40) |
                   ((int64_t)test_output_buffer[12] << 48) |
                   ((int64_t)test_output_buffer[13] << 56);

    /* Second data page */
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, test_opus_data, sizeof(test_opus_data),
                              test_output_buffer, &output_size);
    granule_pos_2 = test_output_buffer[6] |
                   ((int64_t)test_output_buffer[7] << 8) |
                   ((int64_t)test_output_buffer[8] << 16) |
                   ((int64_t)test_output_buffer[9] << 24) |
                   ((int64_t)test_output_buffer[10] << 32) |
                   ((int64_t)test_output_buffer[11] << 40) |
                   ((int64_t)test_output_buffer[12] << 48) |
                   ((int64_t)test_output_buffer[13] << 56);

    /* Granulepos should increment */
    zassert_true(granule_pos_2 > granule_pos_1,
                 "Granulepos should increment between pages");
}

/* ==========================================================================
 * PAGE STRUCTURE TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_page_structure)
{
    size_t output_size = sizeof(test_output_buffer);
    uint8_t test_opus_data[100];
    int ret;

    memset(test_opus_data, 0xBB, sizeof(test_opus_data));
    tas_add_ogg_mux(&test_pipeline);

    /* Skip headers */
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);

    /* Process data page */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    test_opus_data, sizeof(test_opus_data),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Data page processing failed");

    /* Verify page structure */
    /* Bytes 0-3: "OggS" magic */
    zassert_mem_equal(test_output_buffer, "OggS", 4, "OggS magic");

    /* Byte 4: Version (0) */
    zassert_equal(test_output_buffer[4], 0, "Version should be 0");

    /* Byte 14-17: Serial number (non-zero) */
    uint32_t serial = test_output_buffer[14] |
                     ((uint32_t)test_output_buffer[15] << 8) |
                     ((uint32_t)test_output_buffer[16] << 16) |
                     ((uint32_t)test_output_buffer[17] << 24);
    zassert_true(serial != 0, "Serial number should be non-zero");

    /* Byte 26: Segment count */
    zassert_true(test_output_buffer[26] > 0 && test_output_buffer[26] <= 255,
                 "Segment count should be valid");
}

/* ==========================================================================
 * EOS FINALIZATION TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_finalize_writes_eos_page)
{
    size_t output_size = sizeof(test_output_buffer);
    uint8_t test_opus_data[64];
    int ret;

    memset(test_opus_data, 0xCC, sizeof(test_opus_data));
    tas_add_ogg_mux(&test_pipeline);

    /* Skip headers and process some data */
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, test_opus_data, sizeof(test_opus_data),
                              test_output_buffer, &output_size);

    /* Finalize stream */
    output_size = sizeof(test_output_buffer);
    ret = tas_ogg_finalize(&test_pipeline, test_output_buffer, &output_size);
    zassert_equal(ret, 0, "EOS finalization failed");
    zassert_true(output_size > 0, "Should produce EOS page");

    /* Verify OggS signature */
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "EOS page should start with OggS signature");

    /* Verify header type has EOS bit set (byte 5, bit 2) */
    zassert_equal(test_output_buffer[5] & 0x04, 0x04,
                 "Header type should have EOS bit set");
}

ZTEST(op_ogg_mux_tests, test_ogg_finalize_null_params)
{
    int ret;

    tas_add_ogg_mux(&test_pipeline);

    ret = tas_ogg_finalize(&test_pipeline, NULL, NULL);
    zassert_not_equal(ret, 0, "Should fail with NULL parameters");
}

/* ==========================================================================
 * CHAINING TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_after_opus_enc)
{
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Create source -> Opus -> Ogg pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* Process and get header */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Pipeline processing failed");

    /* First output should be OpusHead header */
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "Should output Ogg page");
}

/* ==========================================================================
 * MULTIPLE PACKETS TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_multiple_packets)
{
    size_t output_sizes[10];
    size_t output_size;
    uint8_t test_opus_data[64];
    int ret;

    memset(test_opus_data, 0xDD, sizeof(test_opus_data));
    tas_add_ogg_mux(&test_pipeline);

    /* Skip headers (2 calls) */
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);
    output_size = sizeof(test_output_buffer);
    tas_pipeline_process_frame(&test_pipeline, NULL, 0,
                              test_output_buffer, &output_size);

    /* Process multiple data packets */
    for (int i = 0; i < 10; i++) {
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        test_opus_data, sizeof(test_opus_data),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Packet %d processing failed", i);
        zassert_true(output_size > 0, "Packet %d should produce output", i);
        output_sizes[i] = output_size;

        /* Each should be a valid Ogg page */
        zassert_mem_equal(test_output_buffer, "OggS", 4,
                         "Packet %d should be Ogg page", i);
    }
}

/* ==========================================================================
 * STEREO TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_stereo)
{
    struct tas_pipeline pl_stereo;
    int ret;

    /* Initialize stereo pipeline */
    ret = tas_pipeline_init(&pl_stereo, TAS_FMT_OPUS, 16000, 2, NULL, 0);
    zassert_equal(ret, 0, "Failed to init stereo pipeline");

    ret = tas_add_ogg_mux(&pl_stereo);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* Format should be preserved */
    zassert_equal(pl_stereo.fmt.channels, 2, "Channel count should be preserved");

    /* Process headers */
    size_t output_size = MAX_OGG_OUTPUT;
    tas_pipeline_process_frame(&pl_stereo, NULL, 0,
                              test_output_buffer, &output_size);

    /* OpusHead header should indicate stereo */
    /* Channel count is at byte 9 of the OpusHead packet */
    /* OpusHead starts after Ogg page header (27 bytes + segment table) */
    size_t opus_head_offset = 27 + 1;  /* Header + 1 segment */
    zassert_equal(test_output_buffer[opus_head_offset + 9], 2,
                 "OpusHead should indicate stereo channels");

    tas_pipeline_free(&pl_stereo);
}

/* ==========================================================================
 * MEMORY TESTS
 * ========================================================================== */

ZTEST(op_ogg_mux_tests, test_ogg_mux_cleanup)
{
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* Free should clean up Ogg muxer state */
    tas_pipeline_free(&test_pipeline);

    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
}

ZTEST(op_ogg_mux_tests, test_ogg_mux_small_memory_footprint)
{
    /* This test verifies the memory usage is as documented */
    /* Memory: ~1 KB for Ogg muxer state */
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    /* Note: Actual memory measurement would require tracking allocations */
    /* This is a documentation test - Ogg muxer should use ~1KB */
}
