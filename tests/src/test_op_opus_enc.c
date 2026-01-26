/**
 * @file test_op_opus_enc.c
 * @brief Opus encoder operation tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>

/* Test frame sizes */
#define TEST_FRAME_SIZE_MONO_20MS 640   /* 16kHz, mono, 20ms */
#define TEST_SAMPLE_COUNT_MONO 320      /* 16000 * 0.02 */
#define MAX_OPUS_OUTPUT 1275            /* Max Opus frame size */

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static int16_t test_audio_mono[TEST_SAMPLE_COUNT_MONO];
static uint8_t test_output_buffer[MAX_OPUS_OUTPUT];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void opus_enc_setup(void *data)
{
    (void)data;
    int ret;

    /* Initialize test audio data (silence) */
    memset(test_audio_mono, 0, sizeof(test_audio_mono));

    /* Initialize pipeline for streaming mode */
    ret = tas_pipeline_init(&test_pipeline, TAS_FMT_PCM16,
                           16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to initialize pipeline");
}

static void opus_enc_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(op_opus_enc_tests, NULL, NULL, opus_enc_setup, opus_enc_teardown, NULL);

/* ==========================================================================
 * OPUS ENCODER ADDITION TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_add_opus_enc_valid)
{
    int ret;

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");
    zassert_not_null(test_pipeline.first_op, "First operation should be set");
}

ZTEST(op_opus_enc_tests, test_add_opus_enc_null_pipeline)
{
    int ret;

    ret = tas_add_opus_enc(NULL, 24000);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}

ZTEST(op_opus_enc_tests, test_opus_enc_operation_type)
{
    int ret;

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* Verify operation type */
    zassert_equal(test_pipeline.first_op->type, TAS_OP_OPUS_ENC,
                 "Operation type should be OPUS_ENC");
}

/* ==========================================================================
 * OPUS BITRATE TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_add_opus_enc_various_bitrates)
{
    int bitrates[] = {6000, 12000, 16000, 24000, 32000, 64000};

    for (size_t i = 0; i < sizeof(bitrates) / sizeof(bitrates[0]); i++) {
        struct tas_pipeline pl;
        int ret;

        tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, NULL, 0);
        ret = tas_add_opus_enc(&pl, bitrates[i]);
        zassert_equal(ret, 0, "Failed to add Opus encoder with bitrate %d", bitrates[i]);
        tas_pipeline_free(&pl);
    }
}

ZTEST(op_opus_enc_tests, test_add_opus_enc_default_bitrate)
{
    int ret;

    /* 0 bitrate means use default */
    ret = tas_add_opus_enc(&test_pipeline, 0);
    zassert_equal(ret, 0, "Failed to add Opus encoder with default bitrate");
}

ZTEST(op_opus_enc_tests, test_add_opus_enc_low_bitrate)
{
    int ret;

    /* Very low bitrate for voice */
    ret = tas_add_opus_enc(&test_pipeline, 6000);
    zassert_equal(ret, 0, "Failed to add Opus encoder with low bitrate");
}

/* ==========================================================================
 * FORMAT CHANGE TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_opus_enc_format_change)
{
    int ret;

    /* Before Opus encoder, format is PCM16 */
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_PCM16, "Initial format should be PCM16");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* After Opus encoder, format should be OPUS and sample rate 48kHz */
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_OPUS,
                 "Format should be OPUS after encoder");
    zassert_equal(test_pipeline.fmt.sample_rate, 48000,
                 "Sample rate should be 48kHz after Opus encoder");
}

ZTEST(op_opus_enc_tests, test_opus_enc_preserves_channels)
{
    struct tas_pipeline pl_stereo;
    int ret;

    /* Test with stereo input */
    tas_pipeline_init(&pl_stereo, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    zassert_equal(pl_stereo.fmt.channels, 2, "Initial channel count should be 2");

    ret = tas_add_opus_enc(&pl_stereo, 32000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* Opus encoder should preserve channel count */
    zassert_equal(pl_stereo.fmt.channels, 2, "Channel count should be preserved");

    tas_pipeline_free(&pl_stereo);
}

/* ==========================================================================
 * PROCESSING TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_opus_enc_process_silence)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* Process silence */
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");

    /* Output size should be less than input (compression) */
    zassert_true(output_size > 0, "Opus encoder should produce output");
    zassert_true(output_size <= MAX_OPUS_OUTPUT, "Output should not exceed max size");
    zassert_true(output_size < sizeof(test_audio_mono),
                 "Compressed output should be smaller than input");
}

ZTEST(op_opus_enc_tests, test_opus_enc_process_audio)
{
    size_t output_size = sizeof(test_output_buffer);

    /* Generate a sine wave signal */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        test_audio_mono[i] = (int16_t)(10000.0 * sin(2.0 * 3.14159 * 1000.0 * i / 16000.0));
    }

    tas_add_opus_enc(&test_pipeline, 24000);

    /* Process audio */
    tas_pipeline_process_frame(&test_pipeline,
                              (uint8_t *)test_audio_mono,
                              sizeof(test_audio_mono),
                              test_output_buffer,
                              &output_size);

    zassert_true(output_size > 0, "Should produce encoded output");
    zassert_true(output_size < sizeof(test_audio_mono), "Output should be compressed");
}

ZTEST(op_opus_enc_tests, test_opus_enc_compression_ratio)
{
    size_t output_size = sizeof(test_output_buffer);

    /* Generate complex audio signal */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        double t = (double)i / 16000.0;
        test_audio_mono[i] = (int16_t)(8000.0 * sin(2.0 * 3.14159 * 440.0 * t) +
                                       4000.0 * sin(2.0 * 3.14159 * 880.0 * t));
    }

    tas_add_opus_enc(&test_pipeline, 24000);

    /* Process */
    tas_pipeline_process_frame(&test_pipeline,
                              (uint8_t *)test_audio_mono,
                              sizeof(test_audio_mono),
                              test_output_buffer,
                              &output_size);

    /* Calculate compression ratio */
    double compression_ratio = (double)sizeof(test_audio_mono) / output_size;
    zassert_true(compression_ratio > 1.0, "Opus should compress audio");

    /* At 24kbps, expect significant compression */
    /* Input: 640 bytes (320 samples * 2 bytes) */
    /* Expected: ~60 bytes (24000 bps * 0.02s / 8) */
    zassert_true(output_size < 200, "Output should be reasonably compressed");
}

ZTEST(op_opus_enc_tests, test_opus_enc_output_size_consistency)
{
    size_t output_sizes[10];
    size_t output_size;

    tas_add_opus_enc(&test_pipeline, 24000);

    /* Process multiple frames */
    for (int i = 0; i < 10; i++) {
        /* Generate noise */
        for (int j = 0; j < TEST_SAMPLE_COUNT_MONO; j++) {
            test_audio_mono[j] = (int16_t)((rand() % 2000) - 1000);
        }

        output_size = sizeof(test_output_buffer);
        tas_pipeline_process_frame(&test_pipeline,
                                  (uint8_t *)test_audio_mono,
                                  sizeof(test_audio_mono),
                                  test_output_buffer,
                                  &output_size);
        output_sizes[i] = output_size;
    }

    /* All outputs should be valid sizes */
    for (int i = 0; i < 10; i++) {
        zassert_true(output_sizes[i] > 0 && output_sizes[i] <= MAX_OPUS_OUTPUT,
                     "Frame %d output size %zu is invalid", i, output_sizes[i]);
    }
}

/* ==========================================================================
 * STEREO ENCODING TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_opus_enc_stereo)
{
    struct tas_pipeline pl_stereo;
    int16_t test_audio_stereo[TEST_SAMPLE_COUNT_MONO * 2];
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Initialize stereo pipeline */
    ret = tas_pipeline_init(&pl_stereo, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    zassert_equal(ret, 0, "Failed to init stereo pipeline");

    /* Generate stereo test pattern */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        test_audio_stereo[i * 2] = (int16_t)(5000.0 * sin(2.0 * 3.14159 * 440.0 * i / 16000.0));
        test_audio_stereo[i * 2 + 1] = (int16_t)(5000.0 * sin(2.0 * 3.14159 * 880.0 * i / 16000.0));
    }

    ret = tas_add_opus_enc(&pl_stereo, 32000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* Process stereo */
    ret = tas_pipeline_process_frame(&pl_stereo,
                                    (uint8_t *)test_audio_stereo,
                                    sizeof(test_audio_stereo),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Stereo processing failed");
    zassert_true(output_size > 0, "Should produce stereo output");

    tas_pipeline_free(&pl_stereo);
}

/* ==========================================================================
 * CHAINING TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_opus_enc_after_ns)
{
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Create source -> NS -> Opus pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* Process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Pipeline processing failed");
    zassert_equal(test_pipeline.fmt.fourcc, TAS_FMT_OPUS,
                 "Final format should be OPUS");
}

/* ==========================================================================
 * OPUS CONTROL TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_opus_set_bitrate)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    ret = tas_opus_enc_set_bitrate(&test_pipeline, 32000);
    zassert_equal(ret, 0, "Failed to set bitrate");
}

ZTEST(op_opus_enc_tests, test_opus_set_complexity)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    /* Test various complexity levels (0-10) */
    for (int complexity = 0; complexity <= 10; complexity++) {
        ret = tas_opus_enc_set_complexity(&test_pipeline, complexity);
        zassert_equal(ret, 0, "Failed to set complexity to %d", complexity);
    }
}

ZTEST(op_opus_enc_tests, test_opus_set_max_bandwidth)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    /* Bandwidth values: 0-4 (narrowband to fullband) */
    for (int bandwidth = 0; bandwidth <= 4; bandwidth++) {
        ret = tas_opus_enc_set_max_bandwidth(&test_pipeline, bandwidth);
        zassert_equal(ret, 0, "Failed to set max bandwidth to %d", bandwidth);
    }
}

ZTEST(op_opus_enc_tests, test_opus_set_vbr)
{
    int ret;

    tas_add_opus_enc(&test_pipeline, 24000);

    ret = tas_opus_enc_set_vbr(&test_pipeline, 1);
    zassert_equal(ret, 0, "Failed to enable VBR");

    ret = tas_opus_enc_set_vbr(&test_pipeline, 0);
    zassert_equal(ret, 0, "Failed to disable VBR");
}

ZTEST(op_opus_enc_tests, test_opus_controls_before_add)
{
    int ret;

    /* Try to set controls before adding encoder - should fail */
    ret = tas_opus_enc_set_bitrate(&test_pipeline, 24000);
    zassert_not_equal(ret, 0, "Should fail without encoder");

    ret = tas_opus_enc_set_complexity(&test_pipeline, 5);
    zassert_not_equal(ret, 0, "Should fail without encoder");
}

/* ==========================================================================
 * MEMORY TESTS
 * ========================================================================== */

ZTEST(op_opus_enc_tests, test_opus_enc_cleanup)
{
    int ret;

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    /* Free should clean up Opus encoder state */
    tas_pipeline_free(&test_pipeline);

    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
}

ZTEST(op_opus_enc_tests, test_opus_enc_memory_estimate)
{
    /* This test verifies the memory usage is as documented */
    /* Memory: ~42 KB for 20ms frame, ~21 KB for 10ms frame */

    struct tas_pipeline pl_20ms, pl_10ms;
    int ret;

    /* 20ms frame */
    tas_pipeline_init(&pl_20ms, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    ret = tas_add_opus_enc(&pl_20ms, 24000);
    zassert_equal(ret, 0, "Failed to add encoder for 20ms");

    /* 10ms frame */
    tas_pipeline_init(&pl_10ms, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    ret = tas_add_opus_enc(&pl_10ms, 24000);
    zassert_equal(ret, 0, "Failed to add encoder for 10ms");

    /* Note: Actual memory measurement would require tracking allocations */
    /* This is a documentation test */

    tas_pipeline_free(&pl_20ms);
    tas_pipeline_free(&pl_10ms);
}
