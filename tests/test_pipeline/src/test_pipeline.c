/**
 * @file test_pipeline.c
 * @brief Pipeline unit tests for Zephyr
 *
 * Run with: west build -b native_posix tests/test_pipeline -t run
 */

#include <zephyr/ztest.h>
#include <zephyr/kernel.h>
#include <tas/types.h>
#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/formats.h>

#define TEST_FRAME_SIZE 640  /* 20ms @ 16kHz mono */

static struct tas_pipeline pipeline;
static int16_t test_audio[TEST_FRAME_SIZE / 2];

/* Setup: initialize test audio */
static void pipeline_setup(void)
{
    int i;
    /* Generate simple test pattern */
    for (i = 0; i < TEST_FRAME_SIZE / 2; i++) {
        test_audio[i] = i;
    }
}

/* Test: Pipeline initialization */
static void test_pipeline_init(void)
{
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Pipeline should initialize successfully");

    zassert_equal(pipeline.fmt.fourcc, TAS_FMT_PCM16,
                  "Format should be PCM16");
    zassert_equal(pipeline.fmt.sample_rate, 16000,
                  "Sample rate should be 16kHz");
    zassert_equal(pipeline.fmt.channels, 1,
                  "Should be mono");
    zassert_equal(pipeline.fmt.frame_ms, 20,
                  "Frame size should be 20ms");

    tas_pipeline_free(&pipeline);
}

/* Test: Add operations */
static void test_pipeline_add_operations(void)
{
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Pipeline should initialize");

    /* Add NS operation */
    ret = tas_pipeline_add(&pipeline, TAS_OP_NS,
                           (const int32_t[]){6, 30}, 2);
    zassert_equal(ret, 0, "Should add NS operation");

    /* Add Opus encoder */
    ret = tas_pipeline_add(&pipeline, TAS_OP_OPUS_ENC,
                           (const int32_t[]){32000}, 1);
    zassert_equal(ret, 0, "Should add Opus encoder");

    /* Verify operations are linked */
    zassert_not_null(pipeline.first_op, "Should have first operation");
    zassert_not_null(pipeline.last_op, "Should have last operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_NS,
                  "First operation should be NS");
    zassert_equal(pipeline.last_op->type, TAS_OP_OPUS_ENC,
                  "Last operation should be Opus encoder");

    tas_pipeline_free(&pipeline);
}

/* Test: Stream source */
static void test_pipeline_stream_source(void)
{
    struct tas_source_config config;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Pipeline should initialize");

    config.sample_rate = 16000;
    config.channels = 1;
    config.frame_ms = 20;
    config.user_data = NULL;

    ret = tas_add_stream_source(&pipeline, &config);
    zassert_equal(ret, 0, "Should add stream source");

    zassert_not_null(pipeline.first_op, "Should have operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_SOURCE,
                  "Should be source operation");

    tas_pipeline_free(&pipeline);
}

/* Test: Process frame (pass-through without operations) */
static void test_pipeline_process_frame_passthrough(void)
{
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Pipeline should initialize");

    /* Process without any operations (empty pipeline) */
    output_size = sizeof(output);
    ret = tas_pipeline_process_frame(&pipeline,
                                    (const uint8_t *)test_audio,
                                    TEST_FRAME_SIZE,
                                    output,
                                    &output_size);
    zassert_equal(ret, 0, "Empty pipeline should succeed");
    zassert_equal(output_size, 0, "Empty pipeline should output 0 bytes");

    tas_pipeline_free(&pipeline);
}

/* Test: Performance statistics */
static void test_pipeline_stats(void)
{
    uint8_t output[TEST_FRAME_SIZE];
    size_t output_size;
    tas_perf_stats_t stats;
    int ret;
    int i;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Pipeline should initialize");

    /* Process some frames */
    for (i = 0; i < 10; i++) {
        output_size = sizeof(output);
        tas_pipeline_process_frame(&pipeline,
                                  (const uint8_t *)test_audio,
                                  TEST_FRAME_SIZE,
                                  output,
                                  &output_size);
    }

    /* Get statistics */
    ret = tas_pipeline_get_stats(&pipeline, &stats);
    zassert_equal(ret, 0, "Should get statistics");
    zassert_equal(stats.frame_count, 10,
                  "Should have 10 frames");
    zassert_not_equal(stats.total_us, 0,
                      "Should have non-zero total time");

    /* Reset statistics */
    ret = tas_pipeline_reset_stats(&pipeline);
    zassert_equal(ret, 0, "Should reset statistics");

    ret = tas_pipeline_get_stats(&pipeline, &stats);
    zassert_equal(ret, 0, "Should get statistics after reset");
    zassert_equal(stats.frame_count, 0,
                  "Frame count should be 0 after reset");
    zassert_equal(stats.total_us, 0,
                  "Total time should be 0 after reset");

    tas_pipeline_free(&pipeline);
}

/* Test: Format validation */
static void test_format_validation(void)
{
    struct tas_format fmt;

    /* Valid format */
    fmt.fourcc = TAS_FMT_PCM16;
    fmt.sample_rate = 16000;
    fmt.channels = 1;
    fmt.frame_ms = 20;
    zassert_true(tas_format_validate(&fmt),
                 "Valid format should pass validation");

    /* Invalid sample rate */
    fmt.sample_rate = 100;
    zassert_false(tas_format_validate(&fmt),
                  "Invalid sample rate should fail");

    /* Invalid channels */
    fmt.sample_rate = 16000;
    fmt.channels = 5;
    zassert_false(tas_format_validate(&fmt),
                  "Invalid channel count should fail");

    /* Invalid frame size */
    fmt.channels = 1;
    fmt.frame_ms = 100;
    zassert_false(tas_format_validate(&fmt),
                  "Invalid frame size should fail");
}

/* Test: Format frame size calculation */
static void test_format_frame_size(void)
{
    struct tas_format fmt;
    size_t frame_size;

    fmt.fourcc = TAS_FMT_PCM16;
    fmt.sample_rate = 16000;
    fmt.channels = 1;
    fmt.frame_ms = 20;

    frame_size = tas_format_frame_size(&fmt);
    zassert_equal(frame_size, 640,
                  "Frame size should be 640 bytes (16kHz * 1 ch * 2 bytes * 20ms / 1000)");

    fmt.channels = 2;
    frame_size = tas_format_frame_size(&fmt);
    zassert_equal(frame_size, 1280,
                  "Stereo frame size should be 1280 bytes");
}

/* Test suite */
void test_main(void)
{
    ztest_test_suite(pipeline_tests,
                     ztest_unit_test_setup_teardown(test_pipeline_init,
                                                     pipeline_setup, NULL),
                     ztest_unit_test_setup_teardown(test_pipeline_add_operations,
                                                     pipeline_setup, NULL),
                     ztest_unit_test_setup_teardown(test_pipeline_stream_source,
                                                     pipeline_setup, NULL),
                     ztest_unit_test_setup_teardown(test_pipeline_process_frame_passthrough,
                                                     pipeline_setup, NULL),
                     ztest_unit_test_setup_teardown(test_pipeline_stats,
                                                     pipeline_setup, NULL),
                     ztest_unit_test_setup_teardown(test_format_validation,
                                                     pipeline_setup, NULL),
                     ztest_unit_test_setup_teardown(test_format_frame_size,
                                                     pipeline_setup, NULL));

    ztest_run_test_suite(pipeline_tests);
}
