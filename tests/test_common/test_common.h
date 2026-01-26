/**
 * @file test_common.h
 * @brief Common test utilities and definitions for libtas tests
 */

#ifndef ZEPHYR_TESTS_TEST_COMMON_H_
#define ZEPHYR_TESTS_TEST_COMMON_H_

#include <zephyr/ztest.h>
#include <tas/types.h>
#include <tas/formats.h>
#include <tas/pipeline.h>
#include <stdint.h>
#include <stddef.h>

/*
 * Test frame size constants
 * These are calculated as: sample_rate * channels * (frame_ms / 1000) * bytes_per_sample
 */

/* 16kHz, mono, 20ms = 16000 * 1 * 0.02 * 2 = 640 bytes */
#define TEST_FRAME_SIZE_16K_20MS_MONO 640

/* 16kHz, stereo, 20ms = 16000 * 2 * 0.02 * 2 = 1280 bytes */
#define TEST_FRAME_SIZE_16K_20MS_STEREO 1280

/* 16kHz, mono, 10ms = 16000 * 1 * 0.01 * 2 = 320 bytes */
#define TEST_FRAME_SIZE_16K_10MS_MONO 320

/* 8kHz, mono, 20ms = 8000 * 1 * 0.02 * 2 = 320 bytes */
#define TEST_FRAME_SIZE_8K_20MS_MONO 320

/* Sample count constants */
#define TEST_SAMPLE_COUNT_16K_20MS 320  /* 16000 * 0.02 */
#define TEST_SAMPLE_COUNT_16K_10MS 160  /* 16000 * 0.01 */
#define TEST_SAMPLE_COUNT_8K_20MS  160  /* 8000 * 0.02 */

/*
 * Test audio generation helper functions
 */

/**
 * @brief Generate a sine wave test signal
 * @param buffer Output buffer for the samples
 * @param sample_count Number of samples to generate
 * @param frequency Frequency of the sine wave in Hz
 * @param sample_rate Sample rate in Hz
 * @param amplitude Peak amplitude (0-32767 for int16_t)
 */
void generate_sine_wave(int16_t *buffer, size_t sample_count,
                        int frequency, int sample_rate, int amplitude);

/**
 * @brief Generate silence (all zeros)
 * @param buffer Output buffer for the samples
 * @param sample_count Number of samples to generate
 */
void generate_silence(int16_t *buffer, size_t sample_count);

/**
 * @brief Generate white noise for NS testing
 * @param buffer Output buffer for the samples
 * @param sample_count Number of samples to generate
 * @param amplitude Peak amplitude (0-32767 for int16_t)
 */
void generate_white_noise(int16_t *buffer, size_t sample_count, int amplitude);

/**
 * @brief Generate a combination of sine wave + white noise (for NS testing)
 * @param buffer Output buffer for the samples
 * @param sample_count Number of samples to generate
 * @param frequency Frequency of the sine wave in Hz
 * @param sample_rate Sample rate in Hz
 * @param signal_amplitude Amplitude of the sine wave
 * @param noise_amplitude Amplitude of the noise
 */
void generate_sine_with_noise(int16_t *buffer, size_t sample_count,
                              int frequency, int sample_rate,
                              int signal_amplitude, int noise_amplitude);

/**
 * @brief Compare two audio buffers with tolerance
 * @param buf1 First buffer
 * @param buf2 Second buffer
 * @param sample_count Number of samples to compare
 * @param tolerance Maximum allowed difference per sample
 * @return Number of samples that exceed tolerance
 */
size_t compare_buffers_tolerance(const int16_t *buf1, const int16_t *buf2,
                                 size_t sample_count, int tolerance);

/**
 * @brief Calculate RMS (root mean square) level of a buffer
 * @param buffer Input buffer
 * @param sample_count Number of samples
 * @return RMS level
 */
double calculate_rms(const int16_t *buffer, size_t sample_count);

/**
 * @brief Verify buffer is within expected range
 * @param buffer Input buffer
 * @param sample_count Number of samples
 * @param min_val Minimum expected value
 * @param max_val Maximum expected value
 * @return true if all samples are within range
 */
bool verify_buffer_range(const int16_t *buffer, size_t sample_count,
                         int16_t min_val, int16_t max_val);

#endif /* ZEPHYR_TESTS_TEST_COMMON_H_ */
