/**
 * @file test_full_pipeline.c
 * @brief Full pipeline end-to-end integration tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>

/* Test frame sizes */
#define TEST_FRAME_SIZE_MONO_20MS 640   /* 16kHz, mono, 20ms */
#define TEST_SAMPLE_COUNT_MONO 320      /* 16000 * 0.02 */
#define TEST_FRAME_SIZE_STEREO_20MS 1280 /* 16kHz, stereo, 20ms */
#define MAX_OUTPUT_SIZE 8192

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static int16_t test_audio_mono[TEST_SAMPLE_COUNT_MONO];
static int16_t test_audio_stereo[TEST_SAMPLE_COUNT_MONO * 2];
static uint8_t test_output_buffer[MAX_OUTPUT_SIZE];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void full_pipeline_setup(void *data)
{
    (void)data;
    int ret;

    /* Initialize test audio data - sine wave pattern */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        test_audio_mono[i] = (int16_t)(5000.0 * sin(2.0 * 3.14159 * 440.0 * i / 16000.0));
        test_audio_stereo[i * 2] = test_audio_mono[i];      /* Left */
        test_audio_stereo[i * 2 + 1] = test_audio_mono[i];  /* Right */
    }

    /* Initialize pipeline for streaming mode */
    ret = tas_pipeline_init(&test_pipeline, TAS_FMT_PCM16,
                           16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to initialize pipeline");
}

static void full_pipeline_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(full_pipeline_tests, NULL, NULL, full_pipeline_setup, full_pipeline_teardown, NULL);

/* ==========================================================================
 * BASIC PIPELINE TESTS
 * ========================================================================== */

ZTEST(full_pipeline_tests, test_full_pipeline_source_sink_only)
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

    /* Minimal pipeline: source -> sink */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_basic.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Basic pipeline processing failed");
    zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS, "Output size mismatch");
}

ZTEST(full_pipeline_tests, test_full_pipeline_with_ns)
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

    /* source -> NS -> sink */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_ns.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "NS pipeline processing failed");
}

/* ==========================================================================
 * ENCODING PIPELINE TESTS
 * ========================================================================== */

ZTEST(full_pipeline_tests, test_full_pipeline_opus_encoding)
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

    /* source -> Opus -> sink */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_opus.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Opus pipeline processing failed");
    zassert_true(output_size < sizeof(test_audio_mono),
                 "Opus output should be compressed");
}

ZTEST(full_pipeline_tests, test_full_pipeline_ogg_container)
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

    /* source -> Opus -> Ogg -> sink */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_ogg.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);

    /* First frame: OpusHead header */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Header processing failed");
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "First output should be Ogg header");

    /* Second frame: OpusTags header */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Tags processing failed");

    /* Third frame: data page */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Data page processing failed");
}

/* ==========================================================================
 * COMPLETE PIPELINE TESTS
 * ========================================================================== */

ZTEST(full_pipeline_tests, test_full_pipeline_complete)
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

    /* Complete pipeline: source -> NS -> Opus -> Ogg -> sink */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_complete.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process multiple frames */
    tas_pipeline_alloc(&test_pipeline);
    for (int i = 0; i < 10; i++) {
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        (uint8_t *)test_audio_mono,
                                        sizeof(test_audio_mono),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Frame %d processing failed", i);
        zassert_true(output_size > 0, "Frame %d should produce output", i);
    }

    /* Finalize Ogg stream */
    output_size = sizeof(test_output_buffer);
    ret = tas_ogg_finalize(&test_pipeline, test_output_buffer, &output_size);
    zassert_equal(ret, 0, "Ogg finalization failed");
    zassert_true(output_size > 0, "Should produce EOS page");
}

ZTEST(full_pipeline_tests, test_full_pipeline_stereo)
{
    struct tas_pipeline pl_stereo;
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 2,
        .frame_ms = 20,
        .user_data = NULL
    };
    struct tas_sink_config sink_config = {
        .sample_rate = 16000,
        .channels = 2,
        .frame_ms = 20,
        .write_chunk_size = 4096,
        .user_data = NULL
    };
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Initialize stereo pipeline */
    ret = tas_pipeline_init(&pl_stereo, TAS_FMT_PCM16, 16000, 2, NULL, 0);
    zassert_equal(ret, 0, "Failed to init stereo pipeline");

    /* Complete stereo pipeline */
    ret = tas_add_stream_source(&pl_stereo, &src_config);
    zassert_equal(ret, 0, "Failed to add stereo source");

    ret = tas_add_ns(&pl_stereo, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS (should downmix to mono)");

    ret = tas_add_opus_enc(&pl_stereo, 32000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&pl_stereo);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    ret = tas_add_stream_sink(&pl_stereo, &sink_config, "/tmp/test_stereo.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&pl_stereo);
    for (int i = 0; i < 5; i++) {
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&pl_stereo,
                                        (uint8_t *)test_audio_stereo,
                                        sizeof(test_audio_stereo),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Stereo frame %d processing failed", i);
    }

    tas_pipeline_free(&pl_stereo);
}

/* ==========================================================================
 * PIPELINE RECONFIGURATION TESTS
 * ========================================================================== */

ZTEST(full_pipeline_tests, test_full_pipeline_rebuild)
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

    /* Build first pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_rebuild1.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process some frames */
    tas_pipeline_alloc(&test_pipeline);
    for (int i = 0; i < 3; i++) {
        output_size = sizeof(test_output_buffer);
        tas_pipeline_process_frame(&test_pipeline,
                                   (uint8_t *)test_audio_mono,
                                   sizeof(test_audio_mono),
                                   test_output_buffer,
                                   &output_size);
    }

    /* Reset and rebuild pipeline with different configuration */
    tas_pipeline_reset(&test_pipeline);

    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source after reset");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus after reset");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg after reset");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_rebuild2.raw");
    zassert_equal(ret, 0, "Failed to add sink after reset");

    /* Process with new pipeline */
    tas_pipeline_alloc(&test_pipeline);
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Rebuilt pipeline processing failed");
}

/* ==========================================================================
 * VARIOUS CONFIGURATION TESTS
 * ========================================================================== */

ZTEST(full_pipeline_tests, test_full_pipeline_various_sample_rates)
{
    int sample_rates[] = {8000, 16000, 48000};
    struct tas_source_config src_config = {
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    struct tas_sink_config sink_config = {
        .channels = 1,
        .frame_ms = 20,
        .write_chunk_size = 4096,
        .user_data = NULL
    };

    for (size_t i = 0; i < sizeof(sample_rates) / sizeof(sample_rates[0]); i++) {
        struct tas_pipeline pl;
        size_t output_size = sizeof(test_output_buffer);
        int ret;
        int frame_samples = sample_rates[i] * 20 / 1000;
        int16_t *test_buffer = test_audio_mono;

        /* Initialize pipeline with sample rate */
        ret = tas_pipeline_init(&pl, TAS_FMT_PCM16, sample_rates[i], 1, NULL, 0);
        zassert_equal(ret, 0, "Failed to init pipeline for %d Hz", sample_rates[i]);

        /* Configure source/sink */
        src_config.sample_rate = sample_rates[i];
        sink_config.sample_rate = sample_rates[i];

        /* Build pipeline */
        ret = tas_add_stream_source(&pl, &src_config);
        zassert_equal(ret, 0, "Failed to add source for %d Hz", sample_rates[i]);

        ret = tas_add_ns(&pl, 5, 30);
        zassert_equal(ret, 0, "Failed to add NS for %d Hz", sample_rates[i]);

        ret = tas_add_stream_sink(&pl, &sink_config, "/tmp/test_sr.raw");
        zassert_equal(ret, 0, "Failed to add sink for %d Hz", sample_rates[i]);

        /* Process */
        tas_pipeline_alloc(&pl);
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&pl,
                                        (uint8_t *)test_buffer,
                                        frame_samples * 2,
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Processing failed for %d Hz", sample_rates[i]);
        zassert_equal(output_size, frame_samples * 2,
                     "Output size mismatch for %d Hz", sample_rates[i]);

        tas_pipeline_free(&pl);
    }
}

ZTEST(full_pipeline_tests, test_full_pipeline_various_frame_sizes)
{
    int frame_ms[] = {10, 20, 40};
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .user_data = NULL
    };
    struct tas_sink_config sink_config = {
        .sample_rate = 16000,
        .channels = 1,
        .write_chunk_size = 4096,
        .user_data = NULL
    };

    for (size_t i = 0; i < sizeof(frame_ms) / sizeof(frame_ms[0]); i++) {
        struct tas_pipeline pl;
        size_t output_size = sizeof(test_output_buffer);
        int ret;
        int frame_samples = 16000 * frame_ms[i] / 1000;

        /* Initialize pipeline with frame size */
        ret = tas_pipeline_init(&pl, TAS_FMT_PCM16, 16000, 1, NULL, 0);
        zassert_equal(ret, 0, "Failed to init pipeline for %d ms", frame_ms[i]);

        /* Configure source/sink */
        src_config.frame_ms = frame_ms[i];
        sink_config.frame_ms = frame_ms[i];

        /* Build pipeline */
        ret = tas_add_stream_source(&pl, &src_config);
        zassert_equal(ret, 0, "Failed to add source for %d ms", frame_ms[i]);

        ret = tas_add_ns(&pl, 5, 30);
        zassert_equal(ret, 0, "Failed to add NS for %d ms", frame_ms[i]);

        ret = tas_add_stream_sink(&pl, &sink_config, "/tmp/test_frame.raw");
        zassert_equal(ret, 0, "Failed to add sink for %d ms", frame_ms[i]);

        /* Process */
        tas_pipeline_alloc(&pl);
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&pl,
                                        (uint8_t *)test_audio_mono,
                                        frame_samples * 2,
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Processing failed for %d ms", frame_ms[i]);
        zassert_equal(output_size, frame_samples * 2,
                     "Output size mismatch for %d ms", frame_ms[i]);

        tas_pipeline_free(&pl);
    }
}

/* ==========================================================================
 * PERFORMANCE STATISTICS TESTS
 * ========================================================================== */

ZTEST(full_pipeline_tests, test_full_pipeline_performance_stats)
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
    tas_perf_stats_t stats;
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Build pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_perf.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process multiple frames */
    tas_pipeline_alloc(&test_pipeline);
    for (int i = 0; i < 10; i++) {
        output_size = sizeof(test_output_buffer);
        tas_pipeline_process_frame(&test_pipeline,
                                   (uint8_t *)test_audio_mono,
                                   sizeof(test_audio_mono),
                                   test_output_buffer,
                                   &output_size);
    }

    /* Get statistics */
    ret = tas_pipeline_get_stats(&test_pipeline, &stats);
    zassert_equal(ret, 0, "Failed to get stats");
    zassert_true(stats.frame_count > 0, "Should have processed frames");
    zassert_true(stats.total_us > 0, "Should have total time");

    /* Reset stats */
    ret = tas_pipeline_reset_stats(&test_pipeline);
    zassert_equal(ret, 0, "Failed to reset stats");

    /* Get stats again */
    tas_pipeline_get_stats(&test_pipeline, &stats);
    zassert_equal(stats.frame_count, 0, "Frame count should be reset");
    zassert_equal(stats.total_us, 0, "Total time should be reset");
}
