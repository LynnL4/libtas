/**
 * @file test_streaming.c
 * @brief Streaming API integration tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/formats.h>
#include <string.h>

/* Test frame sizes */
#define TEST_FRAME_SIZE_MONO_20MS 640   /* 16kHz, mono, 20ms */
#define TEST_SAMPLE_COUNT_MONO 320      /* 16000 * 0.02 */
#define MAX_OUTPUT_SIZE 8192

/* Test pipeline and buffers */
static struct tas_pipeline test_pipeline;
static int16_t test_audio_mono[TEST_SAMPLE_COUNT_MONO];
static uint8_t test_output_buffer[MAX_OUTPUT_SIZE];

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void streaming_setup(void *data)
{
    (void)data;
    int ret;

    /* Initialize test audio data */
    for (int i = 0; i < TEST_SAMPLE_COUNT_MONO; i++) {
        test_audio_mono[i] = (int16_t)(1000.0 * sin(2.0 * 3.14159 * 440.0 * i / 16000.0));
    }

    /* Initialize pipeline for streaming mode */
    ret = tas_pipeline_init(&test_pipeline, TAS_FMT_PCM16,
                           16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Failed to initialize pipeline");
}

static void streaming_teardown(void *data)
{
    (void)data;
    tas_pipeline_free(&test_pipeline);
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(streaming_tests, NULL, NULL, streaming_setup, streaming_teardown, NULL);

/* ==========================================================================
 * SINGLE FRAME PROCESSING TESTS
 * ========================================================================== */

ZTEST(streaming_tests, test_streaming_single_frame_source_sink)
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

    /* Create source -> sink pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_stream.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process single frame */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Single frame processing failed");
    zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS, "Output size mismatch");
}

ZTEST(streaming_tests, test_streaming_single_frame_with_ns)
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

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_stream_ns.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process single frame */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Frame processing with NS failed");
    zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS, "Output size mismatch");
}

/* ==========================================================================
 * MULTIPLE FRAME PROCESSING TESTS
 * ========================================================================== */

ZTEST(streaming_tests, test_streaming_multiple_frames)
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
    size_t output_size;
    int ret;

    /* Create pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_multi.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process multiple frames */
    tas_pipeline_alloc(&test_pipeline);
    for (int i = 0; i < 50; i++) {
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        (uint8_t *)test_audio_mono,
                                        sizeof(test_audio_mono),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Frame %d processing failed", i);
        zassert_equal(output_size, TEST_FRAME_SIZE_MONO_20MS,
                     "Frame %d output size mismatch", i);
    }
}

ZTEST(streaming_tests, test_streaming_frame_consistency)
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
    size_t first_output_size, output_size;
    int ret;

    /* Create pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_consist.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process first frame */
    tas_pipeline_alloc(&test_pipeline);
    first_output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &first_output_size);
    zassert_equal(ret, 0, "First frame processing failed");

    /* Process subsequent frames and verify consistency */
    for (int i = 0; i < 10; i++) {
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        (uint8_t *)test_audio_mono,
                                        sizeof(test_audio_mono),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Frame %d processing failed", i);
        zassert_equal(output_size, first_output_size,
                     "Frame %d output size differs from first", i);
    }
}

/* ==========================================================================
 * ZERO-COPY STREAMING TESTS
 * ========================================================================== */

ZTEST(streaming_tests, test_streaming_zero_copy_api)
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
    const uint8_t *ptr;
    size_t output_size;
    int ret;

    /* Create pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_zerocopy.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process using zero-copy API */
    tas_pipeline_alloc(&test_pipeline);
    ptr = tas_pipeline_process_stream(&test_pipeline,
                                     (uint8_t *)test_audio_mono,
                                     sizeof(test_audio_mono),
                                     &output_size);
    zassert_not_null(ptr, "Zero-copy API should return valid pointer");
    zassert_true(output_size > 0, "Should produce output");
}

ZTEST(streaming_tests, test_streaming_zero_copy_multiple_calls)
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
    const uint8_t *ptr;
    size_t output_size;
    int ret;

    /* Create pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_zerocopy_multi.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process multiple frames using zero-copy API */
    tas_pipeline_alloc(&test_pipeline);
    for (int i = 0; i < 10; i++) {
        ptr = tas_pipeline_process_stream(&test_pipeline,
                                         (uint8_t *)test_audio_mono,
                                         sizeof(test_audio_mono),
                                         &output_size);
        zassert_not_null(ptr, "Zero-copy call %d failed", i);
        zassert_true(output_size > 0, "Zero-copy call %d produced no output", i);
    }
}

/* ==========================================================================
 * FULL STREAMING PIPELINE TESTS
 * ========================================================================== */

ZTEST(streaming_tests, test_streaming_full_pipeline)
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
    size_t output_size;
    int ret;

    /* Create source -> NS -> Opus -> Ogg -> sink pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_full.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process */
    tas_pipeline_alloc(&test_pipeline);

    /* First call: OpusHead header */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Header processing failed");
    zassert_mem_equal(test_output_buffer, "OggS", 4,
                     "First output should be Ogg page header");

    /* Second call: OpusTags header */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Tags header processing failed");

    /* Third call: data page */
    output_size = sizeof(test_output_buffer);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_equal(ret, 0, "Data page processing failed");
}

ZTEST(streaming_tests, test_streaming_full_pipeline_multiple_frames)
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
    size_t output_size;
    int ret;

    /* Create full pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_full_multi.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Allocate and process multiple frames */
    tas_pipeline_alloc(&test_pipeline);
    for (int i = 0; i < 20; i++) {
        output_size = sizeof(test_output_buffer);
        ret = tas_pipeline_process_frame(&test_pipeline,
                                        (uint8_t *)test_audio_mono,
                                        sizeof(test_audio_mono),
                                        test_output_buffer,
                                        &output_size);
        zassert_equal(ret, 0, "Frame %d processing failed", i);
        zassert_true(output_size > 0, "Frame %d should produce output", i);
    }
}

/* ==========================================================================
 * FORMAT TRANSITION TESTS
 * ========================================================================== */

ZTEST(streaming_tests, test_streaming_format_transitions)
{
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    uint32_t initial_format, after_ns, after_opus, after_ogg;
    int ret;

    /* Build pipeline step by step and check format transitions */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");
    initial_format = test_pipeline.fmt.fourcc;
    zassert_equal(initial_format, TAS_FMT_PCM16, "Initial format should be PCM16");

    ret = tas_add_ns(&test_pipeline, 5, 30);
    zassert_equal(ret, 0, "Failed to add NS");
    after_ns = test_pipeline.fmt.fourcc;
    zassert_equal(after_ns, TAS_FMT_PCM16, "Format after NS should still be PCM16");

    ret = tas_add_opus_enc(&test_pipeline, 24000);
    zassert_equal(ret, 0, "Failed to add Opus encoder");
    after_opus = test_pipeline.fmt.fourcc;
    zassert_equal(after_opus, TAS_FMT_OPUS, "Format after Opus should be OPUS");

    ret = tas_add_ogg_mux(&test_pipeline);
    zassert_equal(ret, 0, "Failed to add Ogg muxer");
    after_ogg = test_pipeline.fmt.fourcc;
    zassert_equal(after_ogg, TAS_FMT_OGG, "Format after Ogg should be OGG");
}

/* ==========================================================================
 * EDGE CASE TESTS
 * ========================================================================== */

ZTEST(streaming_tests, test_streaming_empty_frame)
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

    /* Create pipeline */
    ret = tas_add_stream_source(&test_pipeline, &src_config);
    zassert_equal(ret, 0, "Failed to add source");

    ret = tas_add_stream_sink(&test_pipeline, &sink_config, "/tmp/test_empty.raw");
    zassert_equal(ret, 0, "Failed to add sink");

    /* Process with zero input size */
    tas_pipeline_alloc(&test_pipeline);
    ret = tas_pipeline_process_frame(&test_pipeline,
                                    NULL,
                                    0,
                                    test_output_buffer,
                                    &output_size);
    /* Should handle gracefully */
    (void)ret;
}

ZTEST(streaming_tests, test_streaming_null_pipeline)
{
    size_t output_size = sizeof(test_output_buffer);
    int ret;

    /* Try to process with NULL pipeline */
    ret = tas_pipeline_process_frame(NULL,
                                    (uint8_t *)test_audio_mono,
                                    sizeof(test_audio_mono),
                                    test_output_buffer,
                                    &output_size);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}
