/**
 * @file test_formats_simple.c
 * @brief Audio format tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/formats.h>
#include <tas/types.h>

ZTEST_SUITE(format_tests, NULL, NULL, NULL, NULL, NULL);

ZTEST(format_tests, test_format_pcm16_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 1, "PCM16 mono format should be valid");
}

ZTEST(format_tests, test_format_pcm16_stereo)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 2,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 1, "PCM16 stereo format should be valid");
}

ZTEST(format_tests, test_format_opus_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_OPUS,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 1, "Opus format should be valid");
}

ZTEST(format_tests, test_format_ogg_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_OGG,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 1, "Ogg format should be valid");
}

ZTEST(format_tests, test_format_invalid_fourcc)
{
    struct tas_format fmt = {
        .fourcc = 0x58585858,  /* 'XXXX' */
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 0, "Invalid FOURCC should fail");
}

ZTEST(format_tests, test_format_null_pointer)
{
    zassert_equal(tas_format_validate(NULL), 0, "NULL pointer should fail");
}

ZTEST(format_tests, test_format_invalid_sample_rate)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 0,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 0, "Zero sample rate should fail");
}

ZTEST(format_tests, test_format_invalid_channels)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 0,
        .frame_ms = 20
    };

    zassert_equal(tas_format_validate(&fmt), 0, "Zero channels should fail");
}

ZTEST(format_tests, test_frame_size_pcm16)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    size_t frame_size = tas_format_frame_size(&fmt);
    /* 16000 Hz * 0.020s * 1 channel * 2 bytes/sample = 640 bytes */
    zassert_equal(frame_size, 640, "PCM16 16kHz mono 20ms frame size should be 640");
}

ZTEST(format_tests, test_frame_size_pcm16_stereo)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 2,
        .frame_ms = 20
    };

    size_t frame_size = tas_format_frame_size(&fmt);
    /* 16000 Hz * 0.020s * 2 channels * 2 bytes/sample = 1280 bytes */
    zassert_equal(frame_size, 1280, "PCM16 16kHz stereo 20ms frame size should be 1280");
}

ZTEST(format_tests, test_frame_size_8k)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 8000,
        .channels = 1,
        .frame_ms = 20
    };

    size_t frame_size = tas_format_frame_size(&fmt);
    /* 8000 Hz * 0.020s * 1 channel * 2 bytes/sample = 320 bytes */
    zassert_equal(frame_size, 320, "PCM16 8kHz mono 20ms frame size should be 320");
}
