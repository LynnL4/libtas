/**
 * @file test_op_ns.c
 * @brief Noise suppression operation tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>

/* Test frame sizes */
#define TEST_FRAME_SIZE_MONO_20MS 640   /* 16kHz, mono, 20ms */
#define TEST_FRAME_SIZE_STEREO_20MS 1280 /* 16kHz, stereo, 20ms */
#define TEST_SAMPLE_COUNT_MONO 320      /* 16000 * 0.02 */
#define TEST_SAMPLE_COUNT_STEREO 640    /* 16000 * 0.02 * 2 */

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static int16_t test_audio_mono[TEST_SAMPLE_COUNT_MONO];
static int16_t test_audio_stereo[TEST_SAMPLE_COUNT_STEREO];
static uint8_t test_output_buffer[TEST_FRAME_SIZE_STEREO_20MS];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void ns_setup(void *data)
{
    (void)data;
    int ret;

    /* Initialize test audio data (silence) */
    memset(test_audio_mono, 0, sizeof(test_audio_mono));
    memset(test_audio_stereo, 0, sizeof(test_audio_stereo));

    /* Initialize pipeline for streaming mode (mono default) */
    ret = tas_pipeline_init(&test_pipeline, TAS_FMT_PCM16,
                           16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to initialize pipeline");
}

static void ns_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(op_ns_tests, NULL, NULL, ns_setup, ns_teardown, NULL);

/* ==========================================================================
 * NS ADDITION TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_add_ns_valid)
{
    int ret;

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");
    zassert_not_null(test_pipeline.first_op, "First operation should be set");
}

ZTEST(op_ns_tests, test_add_ns_null_pipeline)
{
    int ret;

    ret = tas_add_ns(NULL, 5, 30);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}

ZTEST(op_ns_tests, test_ns_operation_type)
{
    int ret;

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    /* Verify operation type */
    zassert_equal(test_pipeline.first_op->type, TAS_OP_NS,
                 "Operation type should be NS");
}

/* ==========================================================================
 * NS PARAMETER TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_various_quality_levels)
{
    /* Test quality levels 0-15 */
    for (int quality = 0; quality <= 15; quality++) {
        struct tas_pipeline pl;
        int ret;

        tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, NULL, 0);
        ret = tas_add_ns(&pl, quality, 30);
        zassert_equal(ret, 0, "Failed to add NS with quality %d", quality);
        tas_pipeline_free(&pl);
    }
}

ZTEST(op_ns_tests, test_ns_various_max_noise)
{
    /* Test various max_noise values (dB) */
    int noise_levels[] = {0, 10, 20, 30, 40, 50};

    for (size_t i = 0; i < sizeof(noise_levels) / sizeof(noise_levels[0]); i++) {
        struct tas_pipeline pl;
        int ret;

        tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, NULL, 0);
        ret = tas_add_ns(&pl, 5, noise_levels[i]);
        zassert_equal(ret, 0, "Failed to add NS with max_noise %d", noise_levels[i]);
        tas_pipeline_free(&pl);
    }
}

/* ==========================================================================
 * PROCESSING TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_process_silence)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    /* Process silence */
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");
    zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS, "Output size mismatch");

    /* Output should still be silence (or close to it) */
    for (size_t i = 0; i < output_size / sizeof(int16_t); i++) {
        zassert_true(abs(((int16_t *)test_output_buffer)[i]) < 10,
                     "Silence output should be near zero at %zu", i);
    }
}

ZTEST(op_ns_tests, test_ns_process_with_noise)
{
    size_t output_size = sizeof(test_output_buffer);

    /* Generate white noise */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        test_audio_mono[i] = (int16_t)((rand() % 2000) - 1000);
    }

    tas_add_ns(&test_pipeline, 5, 30);

    /* Process noise */
    tas_pipeline_process_frame(&test_pipeline,
                              (uint8_t *)test_audio_mono,
                              sizeof(test_audio_mono),
                              test_output_buffer,
                              &output_size);

    zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS, "Output size mismatch");

    /* NS should reduce noise amplitude */
    /* Note: This is a basic check - actual NS effectiveness depends on SpeexDSP */
}

ZTEST(op_ns_tests, test_ns_preserves_signal)
{
    size_t output_size = sizeof(test_output_buffer);
    int16_t input_signal[TEST_SAMPLE_COUNT_MONO];

    /* Generate a sine wave signal */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        input_signal[i] = (int16_t)(10000.0 * sin(2.0 * 3.14159 * 1000.0 * i / 16000.0));
    }

    tas_add_ns(&test_pipeline, 5, 30);

    /* Process signal */
    tas_pipeline_process_frame(&test_pipeline,
                              (uint8_t *)input_signal,
                              sizeof(input_signal),
                              test_output_buffer,
                              &output_size);

    /* NS should preserve the signal structure (not make it zero) */
    int16_t max_output = 0;
    for (size_t i = 0; i < output_size / sizeof(int16_t); i++) {
        int16_t sample = ((int16_t *)test_output_buffer)[i];
        if (abs(sample) > max_output) {
            max_output = abs(sample);
        }
    }

    zassert_true(max_output > 5000, "NS should preserve most of the signal");
}

/* ==========================================================================
 * STEREO PROCESSING TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_stereo_downmix)
{
    struct tas_pipeline pl_stereo;
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Initialize stereo pipeline */
    ret = tas_pipeline_init(&pl_stereo, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    zassert_equal(ret, 0, "Failed to init stereo pipeline");

    /* Add NS (should downmix to mono for processing) */
    ret = tas_add_ns(&pl_stereo, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS to stereo pipeline");

    /* Process stereo */
    ret = tas_pipeline_process_frame(&pl_stereo,
                                    (uint8_t *)test_audio_stereo,
                                    sizeof(test_audio_stereo),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Stereo processing failed");
    zassert_equal(output_size, TEST_FRAME_SIZE_STEREO_20MS, "Output size mismatch");

    tas_pipeline_free(&pl_stereo);
}

ZTEST(op_ns_tests, test_ns_stereo_output_channels_equal)
{
    struct tas_pipeline pl_stereo;
    size_t output_size = sizeof(test_output_buffer);

    /* Create different signals for left and right */
    for (int i = 0; i < TEST_SAMPLE_COUNT_STEREO / 2; i++) {
        test_audio_stereo[i * 2] = 1000;      /* Left */
        test_audio_stereo[i * 2 + 1] = 2000;  /* Right */
    }

    tas_pipeline_init(&pl_stereo, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    tas_add_ns(&pl_stereo, 5, 30);

    /* Process */
    tas_pipeline_process_frame(&pl_stereo,
                              (uint8_t *)test_audio_stereo,
                              sizeof(test_audio_stereo),
                              test_output_buffer,
                              &output_size);

    /* After NS downmix processing, both channels should be equal */
    int16_t *output = (int16_t *)test_output_buffer;
    for (int i = 0; i < TEST_SAMPLE_COUNT_STEREO / 2; i++) {
        zassert_equal(output[i * 2], output[i * 2 + 1],
                     "Stereo channels should be equal after NS downmix at %d", i);
    }

    tas_pipeline_free(&pl_stereo);
}

/* ==========================================================================
 * CHAINING TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_between_source_and_sink)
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
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Create source -> NS -> sink pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_ns.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing failed");
}

/* ==========================================================================
 * MULTIPLE FRAME TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_multiple_frames)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    /* Process multiple frames to test state persistence */
    for (int i = 0; i < 10; i++) {
        /* Generate noise for each frame */
        for (int j = 0; j < TEST_SAMPLE_COUNT_MONO; j++) {
            test_audio_mono[j] = (int16_t)((rand() % 2000) - 1000);
        }

        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        (uint8_t *)test_audio_mono,
                                        sizeof(test_audio_mono),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Frame %d processing failed", i);
        zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS, "Frame %d size mismatch", i);
    }
}

/* ==========================================================================
 * AGC/VAD/DEREVERB CONTROL TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_set_agc)
{
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_ns_set_agc(&test_pipeline, 1, 10, 20);
    zassert_equal(ret, 0, "Failed to set AGC");
}

ZTEST(op_ns_tests, test_ns_set_vad)
{
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_ns_set_vad(&test_pipeline, 1, 50);
    zassert_equal(ret, 0, "Failed to set VAD");
}

ZTEST(op_ns_tests, test_ns_set_dereverb)
{
    int ret;

    tas_add_ns(&test_pipeline, 5, 30);

    ret = tas_ns_set_dereverb(&test_pipeline, 1, 1, 50);
    zassert_equal(ret, 0, "Failed to set dereverb");
}

/* ==========================================================================
 * MEMORY TESTS
 * ========================================================================== */

ZTEST(op_ns_tests, test_ns_cleanup)
{
    int ret;

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    /* Free should clean up SpeexDSP state */
    tas_pipeline_free(&test_pipeline);

    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
}

ZTEST(op_ns_tests, test_ns_multiple_cleanup)
{
    int ret;

    /* Add multiple NS operations */
    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add first NS");

    ret = tas_add_ns(&test_pipeline, 3, 20);
    zassert_equal(ret, 0, "Failed to add second NS");

    /* Cleanup should free all states */
    tas_pipeline_free(&test_pipeline);
    zassert_is_null(test_pipeline.first_op, "Operations should be NULL after free");
}
