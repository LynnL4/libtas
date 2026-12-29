/**
 * @file formats.c
 * @brief Audio format utilities implementation
 */

#include <tas/formats.h>
#include <tas/config.h>
#include <tas/log.h>
#include <string.h>

/* Format name mapping */
static const struct {
    uint32_t fourcc;
    const char *name;
} format_names[] = {
    { TAS_FMT_PCM16, "PCM16" },
    { TAS_FMT_OPUS,  "Opus" },
    { TAS_FMT_OGG,   "Ogg" },
    { TAS_FMT_WAV,   "WAV" },
};

const char *tas_format_name(uint32_t fourcc)
{
    size_t i;

    for (i = 0; i < sizeof(format_names) / sizeof(format_names[0]); i++) {
        if (format_names[i].fourcc == fourcc) {
            return format_names[i].name;
        }
    }

    return "Unknown";
}

size_t tas_format_frame_size(const struct tas_format *fmt)
{
    size_t bytes_per_sample;

    if (!fmt) {
        return 0;
    }

    bytes_per_sample = tas_format_bytes_per_sample(fmt->fourcc);
    if (bytes_per_sample == 0) {
        return 0;
    }

    /* frame_size = sample_rate * channels * bytes_per_sample * frame_ms / 1000 */
    return (fmt->sample_rate * fmt->channels * bytes_per_sample * fmt->frame_ms) / 1000;
}

size_t tas_format_bytes_per_sample(uint32_t fourcc)
{
    switch (fourcc) {
    case TAS_FMT_PCM16:
        return 2;  /* 16-bit PCM */
    case TAS_FMT_OPUS:
        return 0;  /* Variable bitrate */
    case TAS_FMT_OGG:
        return 0;  /* Container format */
    case TAS_FMT_WAV:
        return 0;  /* Container format */
    default:
        return 0;
    }
}

int tas_format_validate(const struct tas_format *fmt)
{
    if (!fmt) {
        return 0;
    }

    /* Validate sample rate */
    if (fmt->sample_rate < 8000 || fmt->sample_rate > 48000) {
        TAS_LOG_ERROR("Invalid sample rate: %u\n", fmt->sample_rate);
        return 0;
    }

    /* Validate channels */
    if (fmt->channels < 1 || fmt->channels > 2) {
        TAS_LOG_ERROR("Invalid channel count: %u\n", fmt->channels);
        return 0;
    }

    /* Validate frame_ms */
    if (fmt->frame_ms < 10 || fmt->frame_ms > 60 ||
        (fmt->sample_rate * fmt->frame_ms) % 1000) {
        TAS_LOG_ERROR("Invalid frame size: %u ms\n", fmt->frame_ms);
        return 0;
    }

    /* Validate FOURCC */
    switch (fmt->fourcc) {
    case TAS_FMT_PCM16:
    case TAS_FMT_OPUS:
    case TAS_FMT_OGG:
    case TAS_FMT_WAV:
        break;
    default:
        TAS_LOG_ERROR("Invalid format: 0x%08X\n", fmt->fourcc);
        return 0;
    }

    return 1;
}
