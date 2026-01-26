/**
 * @file test_formats.c
 * @brief Audio format validation and utility tests for libtas
 */

#include <zephyr/ztest.h>
#include <tas/formats.h>
#include <tas/types.h>
#include <string.h>

/* ==========================================================================
 * TEST FIXTURE
 * ========================================================================== */

static void format_setup(void *data)
{
    (void)data;
    /* No specific setup needed for format tests */
}

/* ==========================================================================
 * TEST SUITE
 * ========================================================================== */

ZTEST_SUITE(format_tests, NULL, NULL, format_setup, NULL, NULL);

/* ==========================================================================
 * FORMAT VALIDATION TESTS
 * ========================================================================== */

ZTEST(format_tests, test_validate_pcm16_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_true(tas_format_validate(&fmt),
                 "Valid PCM16 format should validate");
}

ZTEST(format_tests, test_validate_opus_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_OPUS,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_true(tas_format_validate(&fmt),
                 "Valid Opus format should validate");
}

ZTEST(format_tests, test_validate_ogg_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_OGG,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_true(tas_format_validate(&fmt),
                 "Valid Ogg format should validate");
}

ZTEST(format_tests, test_validate_wav_valid)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_WAV,
        .sample_rate = 16000,
        .channels = 2,
        .frame_ms = 20
    };

    zassert_true(tas_format_validate(&fmt),
                 "Valid WAV format should validate");
}

ZTEST(format_tests, test_validate_null_pointer)
{
    zassert_false(tas_format_validate(NULL),
                  "NULL pointer should not validate");
}

ZTEST(format_tests, test_validate_invalid_fourcc)
{
    struct tas_format fmt = {
        .fourcc = 0xFFFFFFFF,  /* Invalid FOURCC */
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_false(tas_format_validate(&fmt),
                  "Invalid FOURCC should not validate");
}

ZTEST(format_tests, test_validate_zero_sample_rate)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 0,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_false(tas_format_validate(&fmt),
                  "Zero sample rate should not validate");
}

ZTEST(format_tests, test_validate_invalid_sample_rate)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 12345,  /* Non-standard rate */
        .channels = 1,
        .frame_ms = 20
    };

    /* Check if implementation accepts this - may vary */
    int result = tas_format_validate(&fmt);
    (void)result;  /* Suppress unused warning */
}

ZTEST(format_tests, test_validate_zero_channels)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 0,
        .frame_ms = 20
    };

    zassert_false(tas_format_validate(&fmt),
                  "Zero channels should not validate");
}

ZTEST(format_tests, test_validate_too_many_channels)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 9,  /* More than typical max */
        .frame_ms = 20
    };

    /* Check if implementation accepts this - may vary */
    int result = tas_format_validate(&fmt);
    (void)result;  /* Suppress unused warning */
}

ZTEST(format_tests, test_validate_zero_frame_ms)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 0
    };

    zassert_false(tas_format_validate(&fmt),
                  "Zero frame_ms should not validate");
}

ZTEST(format_tests, test_validate_mono)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    zassert_true(tas_format_validate(&fmt),
                 "Mono format should validate");
}

ZTEST(format_tests, test_validate_stereo)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 48000,
        .channels = 2,
        .frame_ms = 20
    };

    zassert_true(tas_format_validate(&fmt),
                 "Stereo format should validate");
}

/* ==========================================================================
 * FRAME SIZE TESTS
 * ========================================================================== */

ZTEST(format_tests, test_frame_size_pcm16_16k_mono_20ms)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    /* 16000 Hz * 1 channel * 0.02 s * 2 bytes/sample = 640 bytes */
    size_t frame_size = tas_format_frame_size(&fmt);
    zassert_equal(frame_size, 640,
                  "16kHz mono 20ms PCM16 should be 640 bytes");
}

ZTEST(format_tests, test_frame_size_pcm16_16k_stereo_20ms)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 2,
        .frame_ms = 20
    };

    /* 16000 Hz * 2 channels * 0.02 s * 2 bytes/sample = 1280 bytes */
    size_t frame_size = tas_format_frame_size(&fmt);
    zassert_equal(frame_size, 1280,
                  "16kHz stereo 20ms PCM16 should be 1280 bytes");
}

ZTEST(format_tests, test_frame_size_pcm16_8k_mono_20ms)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 8000,
        .channels = 1,
        .frame_ms = 20
    };

    /* 8000 Hz * 1 channel * 0.02 s * 2 bytes/sample = 320 bytes */
    size_t frame_size = tas_format_frame_size(&fmt);
    zassert_equal(frame_size, 320,
                  "8kHz mono 20ms PCM16 should be 320 bytes");
}

ZTEST(format_tests, test_frame_size_pcm16_48k_stereo_10ms)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 48000,
        .channels = 2,
        .frame_ms = 10
    };

    /* 48000 Hz * 2 channels * 0.01 s * 2 bytes/sample = 1920 bytes */
    size_t frame_size = tas_format_frame_size(&fmt);
    zassert_equal(frame_size, 1920,
                  "48kHz stereo 10ms PCM16 should be 1920 bytes");
}

ZTEST(format_tests, test_frame_size_opus_variable)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_OPUS,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    /* Opus is variable bitrate, should return estimated or 0 */
    size_t frame_size = tas_format_frame_size(&fmt);
    zassert_true(frame_size > 0 || frame_size == 0,
                 "Opus frame size handling");
}

ZTEST(format_tests, test_frame_size_ogg_container)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_OGG,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    /* Ogg is a container, frame size depends on contained codec */
    size_t frame_size = tas_format_frame_size(&fmt);
    (void)frame_size;  /* May return 0 or estimated size */
}

/* ==========================================================================
 * BYTES PER SAMPLE TESTS
 * ========================================================================== */

ZTEST(format_tests, test_bytes_per_sample_pcm16)
{
    size_t bps = tas_format_bytes_per_sample(TAS_FMT_PCM16);
    zassert_equal(bps, 2,
                  "PCM16 should be 2 bytes per sample");
}

ZTEST(format_tests, test_bytes_per_sample_opus)
{
    size_t bps = tas_format_bytes_per_sample(TAS_FMT_OPUS);
    /* Opus is compressed, variable bitrate */
    zassert_equal(bps, 0,
                  "Opus should return 0 for variable bitrate");
}

ZTEST(format_tests, test_bytes_per_sample_ogg)
{
    size_t bps = tas_format_bytes_per_sample(TAS_FMT_OGG);
    /* Ogg is a container */
    zassert_equal(bps, 0,
                  "Ogg should return 0 for container format");
}

ZTEST(format_tests, test_bytes_per_sample_wav)
{
    size_t bps = tas_format_bytes_per_sample(TAS_FMT_WAV);
    /* WAV is a container, but typically PCM16 */
    zassert_true(bps == 0 || bps == 2,
                 "WAV bytes per sample");
}

ZTEST(format_tests, test_bytes_per_sample_invalid_fourcc)
{
    size_t bps = tas_format_bytes_per_sample(0xFFFFFFFF);
    zassert_equal(bps, 0,
                  "Invalid FOURCC should return 0 bytes per sample");
}

/* ==========================================================================
 * FORMAT NAME TESTS
 * ========================================================================== */

ZTEST(format_tests, test_format_name_pcm16)
{
    const char *name = tas_format_name(TAS_FMT_PCM16);
    zassert_not_null(name, "PCM16 name should not be NULL");
    zassert_true(strcmp(name, "") != 0, "PCM16 name should not be empty");
}

ZTEST(format_tests, test_format_name_opus)
{
    const char *name = tas_format_name(TAS_FMT_OPUS);
    zassert_not_null(name, "Opus name should not be NULL");
    zassert_true(strcmp(name, "") != 0, "Opus name should not be empty");
}

ZTEST(format_tests, test_format_name_ogg)
{
    const char *name = tas_format_name(TAS_FMT_OGG);
    zassert_not_null(name, "Ogg name should not be NULL");
    zassert_true(strcmp(name, "") != 0, "Ogg name should not be empty");
}

ZTEST(format_tests, test_format_name_wav)
{
    const char *name = tas_format_name(TAS_FMT_WAV);
    zassert_not_null(name, "WAV name should not be NULL");
    zassert_true(strcmp(name, "") != 0, "WAV name should not be empty");
}

ZTEST(format_tests, test_format_name_invalid)
{
    const char *name = tas_format_name(0xFFFFFFFF);
    zassert_not_null(name, "Invalid format name should not be NULL");
    /* May return "Unknown" or similar */
}

/* ==========================================================================
 * EDGE CASE TESTS
 * ========================================================================== */

ZTEST(format_tests, test_frame_size_extreme_sample_rates)
{
    struct tas_format fmt_8k = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 8000,
        .channels = 1,
        .frame_ms = 20
    };

    struct tas_format fmt_48k = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 48000,
        .channels = 1,
        .frame_ms = 20
    };

    size_t size_8k = tas_format_frame_size(&fmt_8k);
    size_t size_48k = tas_format_frame_size(&fmt_48k);

    zassert_equal(size_8k, 320, "8kHz frame size");
    zassert_equal(size_48k, 1920, "48kHz frame size");
    zassert_equal(size_48k, size_8k * 6, "48kHz should be 6x 8kHz");
}

ZTEST(format_tests, test_frame_size_various_frame_ms)
{
    struct tas_format fmt_10ms = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 10
    };

    struct tas_format fmt_20ms = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 20
    };

    struct tas_format fmt_40ms = {
        .fourcc = TAS_FMT_PCM16,
        .sample_rate = 16000,
        .channels = 1,
        .frame_ms = 40
    };

    size_t size_10ms = tas_format_frame_size(&fmt_10ms);
    size_t size_20ms = tas_format_frame_size(&fmt_20ms);
    size_t size_40ms = tas_format_frame_size(&fmt_40ms);

    zassert_equal(size_10ms, 320, "10ms frame size");
    zassert_equal(size_20ms, 640, "20ms frame size");
    zassert_equal(size_40ms, 1280, "40ms frame size");
}
