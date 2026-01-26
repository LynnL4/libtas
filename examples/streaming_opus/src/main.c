/**
 * @file streaming_opus.c
 * @brief Streaming Opus encoding example for Zephyr
 *
 * This example demonstrates real-time streaming with:
 * - Microphone input (simulated) -> NS -> Opus Encoder -> Ogg Muxer
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <tas/types.h>
#include <tas/operation.h>
#include <tas/pipeline.h>

/* Frame size: 20ms @ 16kHz mono = 320 samples * 2 bytes */
#define FRAME_SIZE 640
#define NUM_FRAMES 100

/* Simulated microphone input */
static int mic_frame_count = 0;

static int generate_mic_frame(int16_t *buffer, size_t samples)
{
    int i;
    /* Generate 440Hz (A4) sine wave with some noise */
    for (i = 0; i < samples; i++) {
        float t = (mic_frame_count * samples + i) / 16000.0f;
        float signal = 10000.0f * __builtin_sinf(2.0f * 3.14159f * 440.0f * t);
        float noise = 500.0f * ((float)(i % 100) / 100.0f - 0.5f);
        buffer[i] = (int16_t)(signal + noise);
    }
    mic_frame_count++;
    return 0;
}

int main(void)
{
    struct tas_pipeline pipeline;
    struct tas_source_config source_config;
    static uint8_t output_buffer[8192];
    int16_t input_buffer[FRAME_SIZE / 2];
    size_t output_size;
    int ret;
    int i;

    printk("=== libtas Streaming Opus Example ===\n");
    printk("Processing %d frames (%.1f seconds of audio)\n\n",
           NUM_FRAMES, NUM_FRAMES * 0.02f);

    /* Initialize pipeline for streaming (no input buffer) */
    ret = tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    if (ret < 0) {
        printk("Failed to initialize pipeline\n");
        return 0;
    }

    /* Add streaming source */
    source_config.sample_rate = 16000;
    source_config.channels = 1;
    source_config.frame_ms = 20;
    source_config.user_data = NULL;
    ret = tas_add_stream_source(&pipeline, &source_config);
    if (ret < 0) {
        printk("Failed to add stream source\n");
        return 0;
    }
    printk("Added: Stream Source (16kHz, mono)\n");

    /* Add noise suppression */
    ret = tas_pipeline_add(&pipeline, TAS_OP_NS,
                           (const int32_t[]){6, 30}, 2);
    if (ret < 0) {
        printk("Failed to add NS\n");
        return 0;
    }
    printk("Added: Noise Suppression\n");

    /* Add Opus encoder at 32kbps */
    ret = tas_pipeline_add(&pipeline, TAS_OP_OPUS_ENC,
                           (const int32_t[]){32000}, 1);
    if (ret < 0) {
        printk("Failed to add Opus encoder\n");
        return 0;
    }
    printk("Added: Opus Encoder (32kbps)\n");

    /* Add Ogg muxer */
    ret = tas_pipeline_add(&pipeline, TAS_OP_OGG_MUX, NULL, 0);
    if (ret < 0) {
        printk("Failed to add Ogg muxer\n");
        return 0;
    }
    printk("Added: Ogg Muxer\n\n");

    /* Process frames */
    printk("Processing frames...\n");
    for (i = 0; i < NUM_FRAMES; i++) {
        /* Generate input frame (simulated microphone) */
        generate_mic_frame(input_buffer, FRAME_SIZE / 2);

        /* Process frame */
        output_size = sizeof(output_buffer);
        ret = tas_pipeline_process_frame(&pipeline,
                                        (const uint8_t *)input_buffer,
                                        FRAME_SIZE,
                                        output_buffer,
                                        &output_size);

        if (ret < 0) {
            printk("Frame %d: processing failed\n", i);
            break;
        }

        /* In a real application, output_buffer would be written to file/stream */
        if (i < 5) {
            printk("Frame %d: %zu bytes output\n", i, output_size);
        }
    }

    /* Finalize Ogg stream */
    output_size = sizeof(output_buffer);
    ret = tas_ogg_finalize(&pipeline, output_buffer, &output_size);
    if (ret == 0) {
        printk("\nOgg EOS: %zu bytes\n", output_size);
    }

    /* Print statistics */
    tas_perf_stats_t stats;
    ret = tas_pipeline_get_stats(&pipeline, &stats);
    if (ret == 0) {
        printk("\n=== Performance Statistics ===\n");
        printk("Total frames: %llu\n", stats.frame_count);
        printk("Total time: %llu us (%.2f ms)\n",
               stats.total_us, stats.total_us / 1000.0f);
        printk("Avg time: %llu us/frame\n", stats.avg_us_per_frame);
        printk("Min/Max: %llu / %llu us\n", stats.min_us, stats.max_us);

        /* Calculate real-time factor */
        float rt_factor = (stats.avg_us_per_frame / 1000.0f) / 20.0f;
        printk("Real-time factor: %.2f (should be < 1.0)\n", rt_factor);
    }

    /* Cleanup */
    tas_pipeline_free(&pipeline);
    printk("\nExample complete!\n");

    return 0;
}
