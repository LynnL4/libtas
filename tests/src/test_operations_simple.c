/**
 * @file test_operations_simple.c
 * @brief Operations tests for libtas
 *
 * Tests source, resample, and ogg muxer operations (no external dependencies)
 */

#include <zephyr/ztest.h>
#include <tas/pipeline.h>
#include <tas/operation.h>
#include <tas/types.h>

ZTEST_SUITE(operations_tests, NULL, NULL, NULL, NULL, NULL);

ZTEST(operations_tests, test_add_stream_source)
{
    struct tas_pipeline pipeline;
    struct tas_source_config config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
        .user_data = NULL
    };
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_stream_source(&pipeline, &config);
    zassert_equal(ret, 0, "Add stream source should succeed");

    zassert_not_equal(pipeline.first_op, NULL, "Should have an operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_SOURCE, "Should be source operation");

    tas_pipeline_free(&pipeline);
}

ZTEST(operations_tests, test_source_ogg_chain)
{
    struct tas_pipeline pipeline;
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
    };
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_OPUS, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_stream_source(&pipeline, &src_config);
    zassert_equal(ret, 0, "Add source should succeed");

    ret = tas_add_ogg_mux(&pipeline);
    zassert_equal(ret, 0, "Add ogg mux should succeed");

    zassert_not_equal(pipeline.first_op, NULL, "Should have first operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_SOURCE, "First should be source");
    zassert_not_equal(pipeline.first_op->next, NULL, "Source should have next");
    zassert_equal(pipeline.first_op->next->type, TAS_OP_OGG_MUX, "Second should be ogg mux");
    zassert_equal(pipeline.first_op->next->next, NULL, "Ogg mux should be last");

    tas_pipeline_free(&pipeline);
}

ZTEST(operations_tests, test_add_source_null_pipeline)
{
    int ret = tas_add_source(NULL);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}

ZTEST(operations_tests, test_multiple_operations)
{
    struct tas_pipeline pipeline;
    struct tas_source_config src_config = {
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20,
    };
    int ret;
    int count = 0;
    struct tas_base_op *op;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_stream_source(&pipeline, &src_config);
    zassert_equal(ret, 0, "Add first source should succeed");

    ret = tas_add_stream_source(&pipeline, &src_config);
    zassert_equal(ret, 0, "Add second source should succeed");

    for (op = pipeline.first_op; op; op = op->next) {
        count++;
    }
    zassert_equal(count, 2, "Should have 2 operations");

    tas_pipeline_free(&pipeline);
}

/* Ogg muxer tests */
ZTEST_SUITE(ogg_tests, NULL, NULL, NULL, NULL, NULL);

ZTEST(ogg_tests, test_add_ogg_mux)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_OPUS, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_ogg_mux(&pipeline);
    zassert_equal(ret, 0, "Add ogg mux should succeed");

    zassert_not_equal(pipeline.first_op, NULL, "Should have an operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_OGG_MUX, "Should be ogg mux operation");

    tas_pipeline_free(&pipeline);
}

ZTEST(ogg_tests, test_ogg_finalize)
{
    struct tas_pipeline pipeline;
    uint8_t output[1024];
    size_t output_size = sizeof(output);
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_OPUS, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_ogg_mux(&pipeline);
    zassert_equal(ret, 0, "Add ogg mux should succeed");

    ret = tas_ogg_finalize(&pipeline, output, &output_size);
    zassert_equal(ret, 0, "Finalize should succeed");

    tas_pipeline_free(&pipeline);
}

ZTEST(ogg_tests, test_ogg_after_source)
{
    struct tas_pipeline pipeline;
    struct tas_source_config src_config = {16000, 1, 20, NULL};
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_OPUS, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_stream_source(&pipeline, &src_config);
    zassert_equal(ret, 0, "Add source should succeed");

    ret = tas_add_ogg_mux(&pipeline);
    zassert_equal(ret, 0, "Add ogg mux should succeed");

    zassert_equal(pipeline.first_op->type, TAS_OP_SOURCE, "First should be source");
    zassert_equal(pipeline.first_op->next->type, TAS_OP_OGG_MUX, "Second should be ogg mux");

    tas_pipeline_free(&pipeline);
}

/* Resample tests */
ZTEST_SUITE(resample_tests, NULL, NULL, NULL, NULL, NULL);

ZTEST(resample_tests, test_add_resample_upsample)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_resample(&pipeline, 48000);
    zassert_equal(ret, 0, "Add resample should succeed");

    zassert_not_equal(pipeline.first_op, NULL, "Should have an operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_RESAMPLE, "Should be resample operation");
    zassert_equal(pipeline.fmt.sample_rate, 48000, "Sample rate should be 48000");

    tas_pipeline_free(&pipeline);
}

ZTEST(resample_tests, test_add_resample_downsample)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 48000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_resample(&pipeline, 16000);
    zassert_equal(ret, 0, "Add resample should succeed");

    zassert_not_equal(pipeline.first_op, NULL, "Should have an operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_RESAMPLE, "Should be resample operation");
    zassert_equal(pipeline.fmt.sample_rate, 16000, "Sample rate should be 16000");

    tas_pipeline_free(&pipeline);
}

ZTEST(resample_tests, test_add_resample_same_rate)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_resample(&pipeline, 16000);
    zassert_not_equal(ret, 0, "Same rate should fail");

    tas_pipeline_free(&pipeline);
}

ZTEST(resample_tests, test_add_resample_null_pipeline)
{
    int ret = tas_add_resample(NULL, 48000);
    zassert_not_equal(ret, 0, "Should fail with NULL pipeline");
}

ZTEST(resample_tests, test_add_resample_invalid_rate)
{
    struct tas_pipeline pipeline;
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_resample(&pipeline, 0);
    zassert_not_equal(ret, 0, "Should fail with invalid rate");

    ret = tas_add_resample(&pipeline, 200000);
    zassert_not_equal(ret, 0, "Should fail with rate too high");

    tas_pipeline_free(&pipeline);
}

ZTEST(resample_tests, test_resample_after_source)
{
    struct tas_pipeline pipeline;
    struct tas_source_config src_config = {16000, 1, 20, NULL};
    int ret;

    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    zassert_equal(ret, 0, "Init should succeed");

    ret = tas_add_stream_source(&pipeline, &src_config);
    zassert_equal(ret, 0, "Add source should succeed");

    ret = tas_add_resample(&pipeline, 48000);
    zassert_equal(ret, 0, "Add resample should succeed");

    zassert_not_equal(pipeline.first_op, NULL, "Should have first operation");
    zassert_equal(pipeline.first_op->type, TAS_OP_SOURCE, "First should be source");
    zassert_not_equal(pipeline.first_op->next, NULL, "Source should have next");
    zassert_equal(pipeline.first_op->next->type, TAS_OP_RESAMPLE, "Second should be resample");
    zassert_equal(pipeline.fmt.sample_rate, 48000, "Pipeline rate should be 48000");

    tas_pipeline_free(&pipeline);
}
