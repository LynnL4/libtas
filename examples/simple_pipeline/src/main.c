/**
 * @file simple_pipeline.c
 * @brief Simple libtas pipeline example for Zephyr
 *
 * This example demonstrates basic pipeline usage:
 * - Source (PCM data) -> Noise Suppression -> Sink (file)
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <tas/types.h>
#include <tas/operation.h>
#include <tas/pipeline.h>

/* Test audio buffer (20ms @ 16kHz mono = 320 samples * 2 bytes) */
#define FRAME_SIZE 640
#define NUM_FRAMES 50

int main(void)
{
    struct tas_pipeline pipeline;
    int16_t audio_buffer[FRAME_SIZE / 2];
    uint8_t output_buffer[4096];
    size_t output_size;
    int ret;
    int i;

    printk("=== libtas Simple Pipeline Example ===\n");

    /* Initialize pipeline with PCM16 format */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    if (ret < 0) {
        printk("Failed to initialize pipeline\n");
        return 0;
    }
    printk("Pipeline initialized: 16kHz, mono, PCM16\n");

    /* Add noise suppression operation */
    ret = tas_pipeline_add(&pipeline, TAS_OP_NS,
                           (const int32_t[]){6, 30}, 2);
    if (ret < 0) {
        printk("Failed to add NS operation\n");
        return 0;
    }
    printk("Added: Noise Suppression (quality=6, max_noise=30dB)\n");

    /* Generate test audio (sine wave) */
    for (i = 0; i < NUM_FRAMES; i++) {
        int j;
        /* Generate 1kHz sine wave */
        for (j = 0; j < FRAME_SIZE / 2; j++) {
            float t = (i * 320 + j) / 16000.0f;
            audio_buffer[j] = (int16_t)(16000.0f * __builtin_sinf(2.0f * 3.14159f * 1000.0f * t));
        }

        /* Process frame through pipeline */
        output_size = sizeof(output_buffer);
        ret = tas_pipeline_process_frame(&pipeline,
                                        (const uint8_t *)audio_buffer,
                                        FRAME_SIZE,
                                        output_buffer,
                                        &output_size);
        if (ret < 0) {
            printk("Frame %d: processing failed\n", i);
            break;
        }

        if (i % 10 == 0) {
            printk("Processed %d frames, output: %zu bytes\n", i + 1, output_size);
        }
    }

    /* Get performance statistics */
    tas_perf_stats_t stats;
    ret = tas_pipeline_get_stats(&pipeline, &stats);
    if (ret == 0) {
        printk("\n=== Performance Statistics ===\n");
        printk("Total frames: %llu\n", stats.frame_count);
        printk("Avg time: %llu us/frame\n", stats.avg_us_per_frame);
        printk("Min time: %llu us\n", stats.min_us);
        printk("Max time: %llu us\n", stats.max_us);
    }

    /* Cleanup */
    tas_pipeline_free(&pipeline);
    printk("\nExample complete!\n");

    return 0;
}
