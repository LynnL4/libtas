/**
 * @file test_op_source.c
 * @brief Source operation tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>

/* Test frame size: 16kHz, mono, 20ms */
#define TEST_FRAME_SIZE 640
#define TEST_SAMPLE_COUNT 320

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static int16_t test_audio_frame[TEST_SAMPLE_COUNT];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void source_setup(void *data)
{
    (void)data;
    int ret;

    /* Initialize test audio data (silence) */
    memset(test_audio_frame, 0, sizeof(test_audio_frame));

    /* Initialize pipeline for streaming mode */
    ret = tas_pipeline_init(&test_pipeline, TAS_FMT_PCM16,
                           16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to initialize pipeline");
}

static void source_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(op_source_tests, NULL, NULL, source_setup, source_teardown, NULL);

/* ==========================================================================
 * STREAMING SOURCE TESTS
 * ========================================================================== */

ZTEST(op_source_tests, test_add_stream_source_valid)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");
    zassert_not_null(test_pipeline.first_op, "First operation should be set");
}

ZTEST(op_source_tests, test_add_stream_source_null_config)
{
    int ret;

    ret = tas_add_stream_source(&test_pipeline, NULL);
    zassert_not_equal(ret, 0, "Should fail with NULL config");
}

ZTEST(op_source_tests, test_add_stream_source_various_configs)
{
    struct {
        int sample_rate;
        int channels;
        int frame_ms;
        size_t expected_frame_size;
    } configs[] = {
        {8000, 1, 20, 320},
        {16000, 1, 10, 320},
        {16000, 1, 20, 640},
        {16000, 2, 20, 1280},
        {48000, 1, 20, 1920},
    };

    for (size_t i = 0; i < sizeof(configs) / sizeof(configs[0]); i++) {
        struct tas_pipeline pl;
        struct tas_source_config config = {
            .sample_rate = configs[i].sample_rate,
            .channels = configs[i].channels,
            .frame_ms = configs[i].frame_ms,
            .user_data = NULL
        };
        int ret;

        tas_pipeline_init(&pl, TAS_FMT_PCM16, configs[i].sample_rate,
                         configs[i].channels, NULL, 0);

        ret = tas_add_stream_source(&pl, &config);
        zassert_equal(ret, 0, "Failed to add stream source for config %zu", i);
        zassert_equal(pl.fmt.sample_rate, configs[i].sample_rate,
                     "Sample rate mismatch for config %zu", i);
        zassert_equal(pl.fmt.channels, configs[i].channels,
                     "Channel count mismatch for config %zu", i);

        tas_pipeline_free(&pl);
    }
}

ZTEST(op_source_tests, test_stream_source_format_update)
{
    struct tas_source_config config = {
        .sample_rate = 48000,
        .channels = 2,
        .frame_ms = 10,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    /* Verify pipeline format is updated */
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_PCM16, "FOURCC should be PCM16");
    zassert_equal(test_pipeline.fmt.sample_rate, 48000, "Sample rate should be 48000");
    zassert_equal(test_pipeline.fmt.channels, 2, "Channels should be 2");
}

ZTEST(op_source_tests, test_stream_source_operation_type)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    /* Verify operation type */
    zassert_equal(test_pipeline.first_op->type, TAS_OP_SOURCE,
                 "Operation type should be SOURCE");
}

/* ==========================================================================
 * PROCESSING TESTS
 * ========================================================================== */

ZTEST(op_source_tests, test_stream_source_process_frame)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    /* Add source */
    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    /* Allocate ring buffers */
    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_equal(ret, 0, "Failed to allocate ring buffers");

    /* Process a frame */
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    output,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");
    zassert_equal(output_size, TEST_FRAME_SIZE, "Output size mismatch");
}

ZTEST(op_source_tests, test_stream_source_data_pass_through)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    /* Create test pattern */
    for (int i = 0; i < TEST_SAMPLE_COUNT; i++) {
        test_audio_frame[i] = (int16_t)(i * 100);
    }

    /* Add source */
    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    output,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");

    /* Verify data passes through correctly */
    zassert_mem_equal(test_audio_frame, output, sizeof(test_audio_frame),
                     "Data pass-through mismatch");
}

ZTEST(op_source_tests, test_stream_source_process_silence)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    /* Test with silence input */
    memset(test_audio_frame, 0, sizeof(test_audio_frame));

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    output,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");

    /* Verify output is also silence */
    for (size_t i = 0; i < output_size / sizeof(int16_t); i++) {
        zassert_equal(((int16_t *)output)[i], 0, "Silence output mismatch at %zu", i);
    }
}

ZTEST(op_source_tests, test_stream_source_process_null_input)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    NULL,
                                    sizeof(test_audio_frame),
                                    output,
                                    &output_size);
    /* Should handle gracefully (may fail or return 0 bytes) */
    (void)ret;
}

/* ==========================================================================
 * CHAINING TESTS
 * ========================================================================== */

ZTEST(op_source_tests, test_source_first_in_chain)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    /* Verify source is first in chain */
    zassert_equal_ptr(test_pipeline.first_op, test_pipeline.last_op,
                     "Source should be only operation");
}

ZTEST(op_source_tests, test_source_chain_with_sink)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    struct tas_sink_config sink_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .write_chunk_size = 4096,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Verify chain structure */
    zassert_not_null(test_pipeline.first_op, "First op should be set");
    zassert_not_null(test_pipeline.last_op, "Last op should be set");
    zassert_equal_ptr(test_pipeline.first_op->next, test_pipeline.last_op,
                     "Source should link to sink");
}

/* ==========================================================================
 * MEMORY TESTS
 * ========================================================================== */

ZTEST(op_source_tests, test_source_cleanup)
{
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    struct tas_base_op *op;
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &config);
    zassert_equal(ret, 0, "Failed to add stream source");

    /* Store operation pointer */
    op = test_pipeline.first_op;

    /* Free should clean up properly */
    tas_pipeline_free(&test_pipeline);

    /* Verify state was freed (operation should be null) */
    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
    (void)op;  /* Suppress unused warning */
}
