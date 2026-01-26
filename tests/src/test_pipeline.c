/**
 * @file test_pipeline.c
 * @brief Pipeline core unit tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>
#include <stdlib.h>

/* Test buffer size */
#define TEST_BUFFER_SIZE 8192
#define TEST_FRAME_SIZE 640  /* 16kHz, mono, 20ms */

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static uint8_t test_input_buffer[TEST_BUFFER_SIZE];
static uint8_t test_output_buffer[TEST_BUFFER_SIZE];
static int16_t test_audio_frame[TEST_FRAME_SIZE / sizeof(int16_t)];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void pipeline_setup(void *data)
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

static void pipeline_teardown(void *data)
{
    (void)data;
    /* Clean up pipeline */
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(pipeline_tests, NULL, NULL, pipeline_setup, pipeline_teardown, NULL);

/* ==========================================================================
 * INITIALIZATION TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_init_valid_parameters_streaming)
{
    struct tas_pipeline pl;
    int ret;

    /* Test streaming mode initialization (NULL buffer, 0 size) */
    ret = tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to init pipeline in streaming mode");

    /* Verify format is set correctly */
    zassert_equal(pl.fmt.fourcc, TAS_FMT_PCM16, "FOURCC not set");
    zassert_equal(pl.fmt.sample_rate, 16000, "Sample rate not set");
    zassert_equal(pl.fmt.channels, 1, "Channels not set");

    tas_pipeline_free(&pl);
}

ZTEST(pipeline_tests, test_init_valid_parameters_with_buffer)
{
    struct tas_pipeline pl;
    uint8_t buffer[4096];
    int ret;

    /* Test file-based mode initialization */
    ret = tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, buffer, sizeof(buffer));
    zassert_equal(ret, 0, "Failed to init pipeline with buffer");

    tas_pipeline_free(&pl);
}

ZTEST(pipeline_tests, test_init_null_pipeline_pointer)
{
    int ret;

    /* Test NULL pipeline pointer */
    ret = tas_pipeline_init(NULL, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline pointer");
}

ZTEST(pipeline_tests, test_init_various_sample_rates)
{
    struct tas_pipeline pl;
    int ret;

    /* Test various sample rates */
    int rates[] = {8000, 16000, 32000, 48000};

    for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++) {
        ret = tas_pipeline_init(&pl, TAS_FMT_PCM16, rates[i], 1, NULL, 0);
        zassert_equal(ret, 0, "Failed to init with sample rate %d", rates[i]);
        zassert_equal(pl.fmt.sample_rate, rates[i], "Sample rate mismatch");
        tas_pipeline_free(&pl);
    }
}

ZTEST(pipeline_tests, test_init_mono_and_stereo)
{
    struct tas_pipeline pl_mono, pl_stereo;
    int ret;

    /* Test mono */
    ret = tas_pipeline_init(&pl_mono, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to init mono pipeline");
    zassert_equal(pl_mono.fmt.channels, 1, "Mono channel count wrong");
    tas_pipeline_free(&pl_mono);

    /* Test stereo */
    ret = tas_pipeline_init(&pl_stereo, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    zassert_equal(ret, 0, "Failed to init stereo pipeline");
    zassert_equal(pl_stereo.fmt.channels, 2, "Stereo channel count wrong");
    tas_pipeline_free(&pl_stereo);
}

/* ==========================================================================
 * OPERATION ADDITION TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_add_source)
{
    int ret;

    ret = tas_add_source(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add source operation");
    zassert_not_null(test_pipeline.first_op, "First operation should be set");
}

ZTEST(pipeline_tests, test_add_stream_source)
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

ZTEST(pipeline_tests, test_add_sink)
{
    int ret;

    ret = tas_add_sink(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add sink operation");
}

ZTEST(pipeline_tests, test_add_stream_sink)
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

ZTEST(pipeline_tests, test_add_ns)
{
    int ret;

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS operation");
}

ZTEST(pipeline_tests, test_add_ns_various_quality_levels)
{
    int ret;

    /* Test various quality levels */
    for (int quality = 0; quality <= 15; quality++) {
        struct tas_pipeline pl;
        tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, NULL, 0);
        ret = tas_add_ns(&pl, quality, 30);
        zassert_equal(ret, 0, "Failed to add NS with quality %d", quality);
        tas_pipeline_free(&pl);
    }
}

ZTEST(pipeline_tests, test_add_opus_enc)
{
    int ret;

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");
}

ZTEST(pipeline_tests, test_add_opus_enc_default_bitrate)
{
    int ret;

    ret = tas_add_opus_enc(&test_pipeline, 0);
    zassert_equal(ret, 0, "Failed to add Opus encoder with default bitrate");
}

ZTEST(pipeline_tests, test_add_ogg_mux)
{
    int ret;

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");
}

ZTEST(pipeline_tests, test_add_multiple_operations)
{
    int ret;

    /* Add chain: source -> NS -> Opus -> Ogg -> sink */
    ret = tas_add_source(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    ret = tas_add_sink(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add sink");
}

/* ==========================================================================
 * RING BUFFER ALLOCATION TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_alloc_ring_buffers)
{
    int ret;

    /* Add some operations */
    tas_add_source(&test_pipeline);
    tas_add_ns(&test_pipeline, 5, 30);
    tas_add_sink(&test_pipeline);

    /* Allocate ring buffers */
    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_equal(ret, 0, "Failed to allocate ring buffers");
}

ZTEST(pipeline_tests, test_alloc_without_operations)
{
    int ret;

    /* Try to allocate with no operations - should fail or handle gracefully */
    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_true(ret == 0 || ret < 0, "Alloc without operations result");
}

ZTEST(pipeline_tests, test_alloc_multiple_times)
{
    int ret;

    tas_add_source(&test_pipeline);
    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_equal(ret, 0, "First alloc failed");

    /* Second alloc should handle gracefully (no-op or fail) */
    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_true(ret == 0 || ret < 0, "Second alloc result");
}

/* ==========================================================================
 * PIPELINE RESET TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_reset_clears_operations)
{
    /* Add operations */
    tas_add_source(&test_pipeline);
    tas_add_ns(&test_pipeline, 5, 30);
    tas_add_sink(&test_pipeline);

    /* Reset pipeline */
    tas_pipeline_reset(&test_pipeline);

    /* Operations should be cleared */
    zassert_is_null(test_pipeline.first_op, "First op should be NULL after reset");
    zassert_is_null(test_pipeline.last_op, "Last op should be NULL after reset");
}

ZTEST(pipeline_tests, test_reset_allows_reinit)
{
    int ret;

    /* Add and reset */
    tas_add_source(&test_pipeline);
    tas_pipeline_reset(&test_pipeline);

    /* Should be able to add operations again */
    ret = tas_add_source(&test_pipeline);
    zassert_equal(ret, 0, "Should be able to add operations after reset");
}

/* ==========================================================================
 * PIPELINE FREE TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_free_pipeline)
{
    /* Add operations */
    tas_add_source(&test_pipeline);
    tas_add_ns(&test_pipeline, 5, 30);
    tas_add_sink(&test_pipeline);

    /* Free should not crash */
    tas_pipeline_free(&test_pipeline);

    /* Operations should be cleared */
    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
    zassert_is_null(test_pipeline.last_op, "Operations should be NULL after free");
}

ZTEST(pipeline_tests, test_free_empty_pipeline)
{
    /* Free empty pipeline - should not crash */
    tas_pipeline_free(&test_pipeline);
}

ZTEST(pipeline_tests, test_free_multiple_times)
{
    tas_add_source(&test_pipeline);

    /* First free */
    tas_pipeline_free(&test_pipeline);

    /* Second free should not crash */
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * PERFORMANCE STATISTICS TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_get_stats)
{
    tas_perf_stats_t stats;
    int ret;

    ret = tas_pipeline_get_stats(&test_pipeline, &stats);
    zassert_equal(ret, 0, "Failed to get stats");
}

ZTEST(pipeline_tests, test_get_stats_null_pointer)
{
    int ret;

    ret = tas_pipeline_get_stats(&test_pipeline, NULL);
    zassert_not_equal(ret, 0, "Should fail with NULL stats pointer");
}

ZTEST(pipeline_tests, test_reset_stats)
{
    int ret;

    /* Reset stats */
    ret = tas_pipeline_reset_stats(&test_pipeline);
    zassert_equal(ret, 0, "Failed to reset stats");
}

/* ==========================================================================
 * FRAME PROCESSING TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_process_frame_empty_pipeline)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Process with empty pipeline - should fail or return 0 bytes */
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    test_output_buffer,
                                    &output_size);
    zassert_true(ret == 0 || ret < 0, "Empty pipeline frame processing result");
}

ZTEST(pipeline_tests, test_process_frame_with_source_sink)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Create minimal pipeline: source -> sink */
    tas_add_source(&test_pipeline);
    tas_add_sink(&test_pipeline);

    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_equal(ret, 0, "Failed to allocate");

    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    sizeof(test_audio_frame),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");
}

ZTEST(pipeline_tests, test_process_frame_null_input)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    tas_add_source(&test_pipeline);
    tas_add_sink(&test_pipeline);
    tas_pipeline_alloc(&test_pipeline);

    ret = tas_pipeline_process_frame(&test_pipeline,
                                    NULL,
                                    sizeof(test_audio_frame),
                                    test_output_buffer,
                                    &output_size);
    zassert_true(ret < 0, "Should fail with NULL input");
}

ZTEST(pipeline_tests, test_process_frame_zero_input_size)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    tas_add_source(&test_pipeline);
    tas_add_sink(&test_pipeline);
    tas_pipeline_alloc(&test_pipeline);

    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_frame,
                                    0,
                                    test_output_buffer,
                                    &output_size);
    zassert_true(ret == 0 || ret < 0, "Zero input size result");
}

/* ==========================================================================
 * ZERO-COPY PROCESSING TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_process_stream_empty_pipeline)
{
    size_t output_size;
    const uint8_t *ptr;

    /* Process stream with empty pipeline */
    ptr = tas_pipeline_process_stream(&test_pipeline,
                                     (uint8_t *)test_audio_frame,
                                     sizeof(test_audio_frame),
                                     &output_size);
    zassert_true(ptr == NULL || output_size == 0, "Empty pipeline stream processing");
}

ZTEST(pipeline_tests, test_process_stream_with_source_sink)
{
    size_t output_size;
    const uint8_t *ptr;
    int ret;

    /* Create minimal pipeline */
    tas_add_source(&test_pipeline);
    tas_add_sink(&test_pipeline);

    ret = tas_pipeline_alloc(&test_pipeline);
    zassert_equal(ret, 0, "Failed to allocate");

    ptr = tas_pipeline_process_stream(&test_pipeline,
                                     (uint8_t *)test_audio_frame,
                                     sizeof(test_audio_frame),
                                     &output_size);
    zassert_not_null(ptr, "Stream processing should return pointer");
}

/* ==========================================================================
 * NS CONTROL TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_ns_set_agc)
{
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_ns_set_agc(&test_pipeline, 1, 10, 20);
    zassert_equal(ret, 0, "Failed to set AGC");
}

ZTEST(pipeline_tests, test_ns_set_vad)
{
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_ns_set_vad(&test_pipeline, 1, 50);
    zassert_equal(ret, 0, "Failed to set VAD");
}

ZTEST(pipeline_tests, test_ns_set_dereverb)
{
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_ns_set_dereverb(&test_pipeline, 1, 1, 50);
    zassert_equal(ret, 0, "Failed to set dereverb");
}

/* ==========================================================================
 * OPUS CONTROL TESTS
 * ========================================================================== */

ZTEST(pipeline_tests, test_opus_set_bitrate)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    ret = tas_opus_enc_set_bitrate(&test_pipeline, 32000);
    zassert_equal(ret, 0, "Failed to set Opus bitrate");
}

ZTEST(pipeline_tests, test_opus_set_complexity)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    ret = tas_opus_enc_set_complexity(&test_pipeline, 5);
    zassert_equal(ret, 0, "Failed to set Opus complexity");
}

ZTEST(pipeline_tests, test_opus_set_max_bandwidth)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    ret = tas_opus_enc_set_max_bandwidth(&test_pipeline, 0);
    zassert_equal(ret, 0, "Failed to set Opus max bandwidth");
}

ZTEST(pipeline_tests, test_opus_set_vbr)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    ret = tas_opus_enc_set_vbr(&test_pipeline, 1);
    zassert_equal(ret, 0, "Failed to set Opus VBR");
}
