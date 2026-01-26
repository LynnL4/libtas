/**
 * @file test_pipeline_simple.c
 * @brief Pipeline tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/types.h>
#include <tas/operation.h>

ZTEST_SUITE(pipeline_tests, NULL, NULL, NULL, NULL, NULL);

ZTEST(pipeline_tests, test_pipeline_init_valid)
{
    struct tas_pipeline pipeline;
    int ret;

    /* Initialize for streaming mode (NULL buffer, 0 size) */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Pipeline init should succeed");

    /* Check format is set correctly */
    zassert_equal(pipeline.fmt.fourcc, TAS_FMT_PCM16, "FOURCC should match");
    zassert_equal(pipeline.fmt.sample_rate, 16000, "Sample rate should match");
    zassert_equal(pipeline.fmt.channels, 1, "Channels should match");
    zassert_equal(pipeline.fmt.frame_ms, 20, "Frame size should default to 20ms");

    /* Clean up */
    tas_pipeline_free(&pipeline);
}

ZTEST(pipeline_tests, test_pipeline_init_null_pointer)
{
    int ret;

    /* NULL pipeline pointer */
    ret = tas_pipeline_init(NULL, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline pointer");
}

ZTEST(pipeline_tests, test_pipeline_init_various_sample_rates)
{
    struct tas_pipeline pipeline;
    int ret;

    /* 8 kHz */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 8000, 1, NULL, 0);
    zassert_equal(ret, 0, "8kHz should be valid");
    zassert_equal(pipeline.fmt.sample_rate, 8000, "Sample rate should be 8000");
    tas_pipeline_free(&pipeline);

    /* 16 kHz */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "16kHz should be valid");
    zassert_equal(pipeline.fmt.sample_rate, 16000, "Sample rate should be 16000");
    tas_pipeline_free(&pipeline);

    /* 48 kHz */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 48000, 1, NULL, 0);
    zassert_equal(ret, 0, "48kHz should be valid");
    zassert_equal(pipeline.fmt.sample_rate, 48000, "Sample rate should be 48000");
    tas_pipeline_free(&pipeline);
}

ZTEST(pipeline_tests, test_pipeline_init_mono_and_stereo)
{
    struct tas_pipeline pipeline;
    int ret;

    /* Mono */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Mono should be valid");
    zassert_equal(pipeline.fmt.channels, 1, "Should be mono");
    tas_pipeline_free(&pipeline);

    /* Stereo */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    zassert_equal(ret, 0, "Stereo should be valid");
    zassert_equal(pipeline.fmt.channels, 2, "Should be stereo");
    tas_pipeline_free(&pipeline);
}

ZTEST(pipeline_tests, test_pipeline_reset_clears_operations)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    /* Reset clears operations */
    tas_pipeline_reset(&pipeline);

    /* After reset, operations should be NULL */
    zassert_equal(pipeline.first_op, NULL, "First op should be NULL after reset");
    zassert_equal(pipeline.last_op, NULL, "Last op should be NULL after reset");

    tas_pipeline_free(&pipeline);
}

ZTEST(pipeline_tests, test_pipeline_free_empty_pipeline)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    /* Free should work on empty pipeline */
    tas_pipeline_free(&pipeline);

    /* After free, operations should be NULL */
    zassert_equal(pipeline.first_op, NULL, "First op should be NULL after free");
    zassert_equal(pipeline.last_op, NULL, "Last op should be NULL after free");
}

ZTEST(pipeline_tests, test_pipeline_reset_stats)
{
    struct tas_pipeline pipeline;
    tas_perf_stats_t stats;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    /* Reset stats should work */
    ret = tas_pipeline_reset_stats(&pipeline);
    zassert_equal(ret, 0, "Reset stats should succeed");

    /* Get stats should work */
    ret = tas_pipeline_get_stats(&pipeline, &stats);
    zassert_equal(ret, 0, "Get stats should succeed");

    /* Stats should be zero for empty pipeline */
    zassert_equal(stats.frame_count, 0, "Frame count should be 0");

    tas_pipeline_free(&pipeline);
}

ZTEST(pipeline_tests, test_pipeline_process_frame_empty_pipeline)
{
    struct tas_pipeline pipeline;
    uint8_t input[640] = {0};
    uint8_t output[640];
    size_t output_size = sizeof(output);
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    /* Processing with no operations succeeds but does nothing */
    ret = tas_pipeline_process_frame(&pipeline, input, sizeof(input), output, &output_size);
    zassert_equal(ret, 0, "Empty pipeline returns success");

    tas_pipeline_free(&pipeline);
}

ZTEST(pipeline_tests, test_pipeline_process_frame_null_input)
{
    struct tas_pipeline pipeline;
    uint8_t output[640];
    size_t output_size = sizeof(output);
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    /* NULL input is handled gracefully */
    ret = tas_pipeline_process_frame(&pipeline, NULL, 640, output, &output_size);
    zassert_equal(ret, 0, "NULL input returns success");

    tas_pipeline_free(&pipeline);
}
