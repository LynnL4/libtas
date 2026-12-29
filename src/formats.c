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
    { TAS_FMT_U8, "U8" },
    { TAS_FMT_S24LE, "S24LE" },
    { TAS_FMT_S32LE, "S32LE" },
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

size_t tas_format_frame_samples(const struct tas_format *fmt)
{
    if (!fmt || fmt->sample_rate < TAS_MIN_RATE || fmt->sample_rate > TAS_MAX_RATE ||
        fmt->frame_ms > TAS_MAX_FRAME_MS) return 0;
    uint32_t scaled = fmt->sample_rate * fmt->frame_ms;
    if (fmt->frame_samples) {
        if (fmt->frame_samples * 1000u > fmt->sample_rate * TAS_MAX_FRAME_MS ||
            (scaled && scaled != fmt->frame_samples * 1000u)) return 0;
        return fmt->frame_samples;
    }
    return scaled % 1000 ? 0 : scaled / 1000;
}

size_t tas_format_frame_size(const struct tas_format *fmt)
{
    if (!fmt || !fmt->channels || fmt->channels > TAS_MAX_CHANNELS) return 0;
    return tas_format_frame_samples(fmt) * fmt->channels *
           tas_format_bytes_per_sample(fmt->fourcc);
}

size_t tas_format_bytes_per_sample(uint32_t fourcc)
{
    switch (fourcc) {
    case TAS_FMT_U8: return 1;
    case TAS_FMT_S24LE: return 3;
    case TAS_FMT_S32LE: return 4;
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
    if (!tas_format_frame_samples(fmt) || !fmt->channels ||
        fmt->channels > TAS_MAX_CHANNELS) return 0;

    /* Validate FOURCC */
    switch (fmt->fourcc) {
    case TAS_FMT_U8:
    case TAS_FMT_S24LE:
    case TAS_FMT_S32LE:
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
