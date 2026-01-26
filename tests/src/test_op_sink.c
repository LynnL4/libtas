/**
 * @file test_op_sink.c
 * @brief Sink operation tests for libtas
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

static void sink_setup(void *data)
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

static void sink_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(op_sink_tests, NULL, NULL, sink_setup, sink_teardown, NULL);

/* ==========================================================================
 * SINK ADDITION TESTS
 * ========================================================================== */

ZTEST(op_sink_tests, test_add_sink_valid)
{
    int ret;

    ret = tas_add_sink(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add sink");
    zassert_not_null(test_pipeline.first_op, "First operation should be set");
}

ZTEST(op_sink_tests, test_add_sink_null_pipeline)
{
    int ret;

    ret = tas_add_sink(NULL);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}

ZTEST(op_sink_tests, test_sink_operation_type)
{
    int ret;

    ret = tas_add_sink(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add sink");

    /* Verify operation type */
    zassert_equal(test_pipeline.first_op->type, TAS_OP_SINK,
                 "Operation type should be SINK");
}

/* ==========================================================================
 * STREAMING SINK TESTS
 * ========================================================================== */

ZTEST(op_sink_tests, test_add_stream_sink_valid)
{
    struct tas_sink_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .write_chunk_size = 4096,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_sink(&test_pipeline, &config, "/tmp/test_output.raw");
    zassert_equal(ret, 0, "Failed to add stream sink");
}

ZTEST(op_sink_tests, test_add_stream_sink_null_config)
{
    int ret;

    ret = tas_add_stream_sink(&test_pipeline, NULL, "/tmp/test_output.raw");
    zassert_not_equal(ret, 0, "Should fail with NULL config");
}

ZTEST(op_sink_tests, test_add_stream_sink_null_path)
{
    struct tas_sink_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .write_chunk_size = 4096,
        .user_data = NULL
    };
    int ret;

    /* NULL path should use default "output.wav" */
    ret = tas_add_stream_sink(&test_pipeline, &config, NULL);
    zassert_equal(ret, 0, "Should succeed with NULL path (uses default)");
}

ZTEST(op_sink_tests, test_add_stream_sink_various_configs)
{
    struct {
        int sample_rate;
        int channels;
        int frame_ms;
        size_t write_chunk_size;
    } configs[] = {
        {8000, 1, 20, 2048},
        {16000, 1, 20, 4096},
        {16000, 2, 20, 8192},
        {48000, 1, 10, 4096},
    };

    for (size_t i = 0; i < sizeof(configs) / sizeof(configs[0]); i++) {
        struct tas_pipeline pl;
        struct tas_sink_config config = {
            .sample_rate = configs[i].sample_rate,
            .channels = configs[i].channels,
            .frame_ms = configs[i].frame_ms,
            .write_chunk_size = configs[i].write_chunk_size,
            .user_data = NULL
        };
        int ret;
        char path[64];

        tas_pipeline_init(&pl, TAS_FMT_PCM16, configs[i].sample_rate,
                         configs[i].channels, NULL, 0);

        snprintf(path, sizeof(path), "/tmp/test_sink_%zu.raw", i);

        ret = tas_add_stream_sink(&pl, &config, path);
        zassert_equal(ret, 0, "Failed to add stream sink for config %zu", i);

        tas_pipeline_free(&pl);
    }
}

ZTEST(op_sink_tests, test_stream_sink_format_update)
{
    struct tas_sink_config config = {
        .sample_rate = 48000,
        .channels = 2,
        .frame_ms = 10,
        .write_chunk_size = 8192,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_sink(&test_pipeline, &config, "/tmp/test_output.raw");
    zassert_equal(ret, 0, "Failed to add stream sink");

    /* Verify pipeline format is updated */
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_PCM16, "FOURCC should be PCM16");
    zassert_equal(test_pipeline.fmt.sample_rate, 48000, "Sample rate should be 48000");
    zassert_equal(test_pipeline.fmt.channels, 2, "Channels should be 2");
}

/* ==========================================================================
 * PROCESSING TESTS
 * ========================================================================== */

ZTEST(op_sink_tests, test_sink_with_source_pipeline)
{
    struct tas_source_config src_config = {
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
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    /* Create source -> sink pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_sink.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    output,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");
}

ZTEST(op_sink_tests, test_sink_data_pass_through)
{
    struct tas_source_config src_config = {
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
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    /* Create test pattern */
    for (int i = 0; i < TEST_SAMPLE_COUNT; i++) {
        test_audio_frame[i] = (int16_t)(i * 100);
    }

    /* Create pipeline */
    tas_add_stream_source(&test_pipeline, &src_config);
    tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_sink.raw");
    tas_pipeline_alloc(&test_pipeline);

    /* Process frame */
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    output,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");
    zassert_equal(output_size, TEST_FRAME_SIZE, "Output size mismatch");
}

ZTEST(op_sink_tests, test_sink_multiple_frames)
{
    struct tas_source_config src_config = {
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
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size;
    int ret;

    /* Create pipeline */
    tas_add_stream_source(&test_pipeline, &src_config);
    tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_sink_multi.raw");
    tas_pipeline_alloc(&test_pipeline);

    /* Process multiple frames */
    for (int i = 0; i < 10; i++) {
        output_size = sizeof(output);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        (uint8_t *)test_audio_frame,
                                        sizeof(test_audio_frame),
                                        output,
                                        &output_size);
        zassert_equal(ret, 0, "Frame %d processing failed", i);
        zassert_equal(output_size, TEST_FRAME_SIZE, "Frame %d output size mismatch", i);
    }
}

/* ==========================================================================
 * CHAINING TESTS
 * ========================================================================== */

ZTEST(op_sink_tests, test_sink_last_in_chain)
{
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_sink(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add sink");

    /* Verify sink is last in chain */
    zassert_not_null(test_pipeline.last_op, "Last op should be set");
    zassert_equal(test_pipeline.last_op->type, TAS_OP_SINK,
                 "Last op should be SINK");
}

ZTEST(op_sink_tests, test_sink_between_operations)
{
    struct tas_source_config src_config = {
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

    /* Create source -> NS -> sink pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_sink_mid.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Verify sink is last */
    zassert_equal(test_pipeline.last_op->type, TAS_OP_SINK,
                 "Last op should be SINK");
}

/* ==========================================================================
 * MEMORY TESTS
 * ========================================================================== */

ZTEST(op_sink_tests, test_sink_cleanup)
{
    struct tas_sink_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .write_chunk_size = 4096,
        .user_data = NULL
    };
    int ret;

    ret = tas_add_stream_sink(&test_pipeline, &config, "/tmp/test_sink_cleanup.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Free should clean up properly (close file) */
    tas_pipeline_free(&test_pipeline);

    /* Verify state was freed */
    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
}

ZTEST(op_sink_tests, test_sink_cleanup_after_processing)
{
    struct tas_source_config src_config = {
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
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size = sizeof(output);
    int ret;

    /* Create and process pipeline */
    tas_add_stream_source(&test_pipeline, &src_config);
    tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_sink_proc.raw");
    tas_pipeline_alloc(&test_pipeline);

    /* Process some frames */
    for (int i = 0; i < 5; i++) {
        output_size = sizeof(output);
        tas_pipeline_process_frame(&test_pipeline,
                                   (uint8_t *)test_audio_frame,
                                   sizeof(test_audio_frame),
                                   output,
                                   &output_size);
    }

    /* Cleanup should not crash */
    tas_pipeline_free(&test_pipeline);
    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
}
