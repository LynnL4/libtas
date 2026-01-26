/**
 * @file test_common.c
 * @brief Common test utilities implementation for libtas tests
 */

#include "test_common.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

#define TWO_PI (2.0 * 3.14159265358979323846)

void generate_sine_wave(int16_t *buffer, size_t sample_count,
                        int frequency, int sample_rate, int amplitude)
{
    if (!buffer || sample_count == 0) {
        return;
    }

    for (size_t i = 0; i < sample_count; i++) {
        double t = (double)i / sample_rate;
        double value = amplitude * sin(TWO_PI * frequency * t);
        buffer[i] = (int16_t)value;
    }
}

void generate_silence(int16_t *buffer, size_t sample_count)
{
    if (!buffer || sample_count == 0) {
        return;
    }

    for (size_t i = 0; i < sample_count; i++) {
        buffer[i] = 0;
    }
}

void generate_white_noise(int16_t *buffer, size_t sample_count, int amplitude)
{
    if (!buffer || sample_count == 0) {
        return;
    }

    for (size_t i = 0; i < sample_count; i++) {
        /* Generate random values in [-amplitude, amplitude] */
        double normalized = (double)rand() / RAND_MAX;  /* [0, 1] */
        double value = 2.0 * amplitude * (normalized - 0.5);  /* [-amplitude, amplitude] */
        buffer[i] = (int16_t)value;
    }
}

void generate_sine_with_noise(int16_t *buffer, size_t sample_count,
                              int frequency, int sample_rate,
                              int signal_amplitude, int noise_amplitude)
{
    if (!buffer || sample_count == 0) {
        return;
    }

    for (size_t i = 0; i < sample_count; i++) {
        double t = (double)i / sample_rate;
        double signal = signal_amplitude * sin(TWO_PI * frequency * t);

        /* Add white noise */
        double normalized = (double)rand() / RAND_MAX;
        double noise = 2.0 * noise_amplitude * (normalized - 0.5);

        buffer[i] = (int16_t)(signal + noise);
    }
}

size_t compare_buffers_tolerance(const int16_t *buf1, const int16_t *buf2,
                                 size_t sample_count, int tolerance)
{
    size_t diff_count = 0;

    if (!buf1 || !buf2 || sample_count == 0) {
        return 0;
    }

    for (size_t i = 0; i < sample_count; i++) {
        int diff = abs(buf1[i] - buf2[i]);
        if (diff > tolerance) {
            diff_count++;
        }
    }

    return diff_count;
}

double calculate_rms(const int16_t *buffer, size_t sample_count)
{
    double sum = 0.0;

    if (!buffer || sample_count == 0) {
        return 0.0;
    }

    for (size_t i = 0; i < sample_count; i++) {
        double sample = (double)buffer[i];
        sum += sample * sample;
    }

    return sqrt(sum / sample_count);
}

bool verify_buffer_range(const int16_t *buffer, size_t sample_count,
                         int16_t min_val, int16_t max_val)
{
    if (!buffer || sample_count == 0) {
        return false;
    }

    for (size_t i = 0; i < sample_count; i++) {
        if (buffer[i] < min_val || buffer[i] > max_val) {
            return false;
        }
    }

    return true;
}
