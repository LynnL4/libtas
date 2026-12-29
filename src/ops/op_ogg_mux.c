/**
 * @file op_ogg_mux.c
 * @brief Ogg muxer operation (Opus in Ogg) - Self-implemented, no libogg dependency
 *
 * Memory: ~1 KB (Ogg page headers and state)
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include "../port.h"
#include "opus_internal.h"
#include <errno.h>
#include <tas/config.h>
#include <tas/log.h>
#include <string.h>

/* Ogg page constants */
#define OGG_PAGE_HEADER_SIZE 27
#define OGG_MAX_SEGMENTS 255

/* Ogg muxer state */
struct ogg_mux_state {
    int serial;
    int page_num;
    int packet_count;
    struct tas_base_op *encoder;
    uint16_t preskip;
    unsigned packet_slot;
    int headers_written;
    int eos_written;
    int sample_rate;         /* Original sample rate in OpusHead */
    int frame_ms;            /* Frame size in ms */
    int64_t granule_pos;     /* Current granule position */
};

/* Compute the Ogg checksum without embedding lookup tables in MCU flash. */
static uint32_t update_crc(uint32_t crc, const uint8_t *data, int size)
{
    while (size-- > 0) {
        crc ^= (uint32_t)*data++ << 24;
        for (unsigned bit = 0; bit < 8; bit++)
            crc = (crc << 1) ^ ((crc >> 31) ? 0x04c11db7u : 0);
    }
    return crc;
}

/* Write Ogg page to output buffer */
static size_t write_ogg_page(struct ogg_mux_state *state,
                              uint8_t *output, size_t output_size,
                              const uint8_t *segments, int num_segments,
                              const uint8_t *data, int data_len,
                              int64_t granule_pos, int header_type)
{
    uint8_t *page_data;
    uint32_t crc;
    int total_len;
    size_t written;

    /* Calculate total page size */
    total_len = OGG_PAGE_HEADER_SIZE + num_segments + data_len;

    /* Check output space */
    if ((size_t)total_len > output_size) {
        return 0;  /* Not enough space */
    }

    page_data = output;

    /* Build header */
    memcpy(page_data, "OggS", 4);
    page_data[4] = 0;                          /* Version */
    page_data[5] = header_type;                /* Header type */

    /* Granule position (64-bit little-endian) */
    page_data[6] = granule_pos & 0xFF;
    page_data[7] = (granule_pos >> 8) & 0xFF;
    page_data[8] = (granule_pos >> 16) & 0xFF;
    page_data[9] = (granule_pos >> 24) & 0xFF;
    page_data[10] = (granule_pos >> 32) & 0xFF;
    page_data[11] = (granule_pos >> 40) & 0xFF;
    page_data[12] = (granule_pos >> 48) & 0xFF;
    page_data[13] = (granule_pos >> 56) & 0xFF;

    /* Bitstream serial number */
    page_data[14] = state->serial & 0xFF;
    page_data[15] = (state->serial >> 8) & 0xFF;
    page_data[16] = (state->serial >> 16) & 0xFF;
    page_data[17] = (state->serial >> 24) & 0xFF;

    /* Page sequence number */
    page_data[18] = state->page_num & 0xFF;
    page_data[19] = (state->page_num >> 8) & 0xFF;
    page_data[20] = (state->page_num >> 16) & 0xFF;
    page_data[21] = (state->page_num >> 24) & 0xFF;

    /* CRC placeholder (zeros) */
    page_data[22] = 0;
    page_data[23] = 0;
    page_data[24] = 0;
    page_data[25] = 0;

    /* Segment count */
    page_data[26] = num_segments;

    /* Segment table */
    if (num_segments) memcpy(page_data + OGG_PAGE_HEADER_SIZE, segments, num_segments);

    /* Data */
    if (data && data_len > 0) {
        memcpy(page_data + OGG_PAGE_HEADER_SIZE + num_segments, data, data_len);
    }

    /* Calculate CRC */
    crc = 0;
    crc = update_crc(crc, page_data, 27 + num_segments);  /* Header with CRC=0 */
    crc = update_crc(crc, page_data + 27 + num_segments, data_len);  /* Body */

    /* Write CRC (little-endian) */
    page_data[22] = crc & 0xFF;
    page_data[23] = (crc >> 8) & 0xFF;
    page_data[24] = (crc >> 16) & 0xFF;
    page_data[25] = (crc >> 24) & 0xFF;

    state->page_num++;
    written = total_len;

    TAS_LOG_DEBUG("Ogg: wrote page %zu bytes (granulepos=%lld)\n",
                  written, (long long)granule_pos);

    return written;
}

/* Write OpusHead header */
static size_t write_opus_head(struct ogg_mux_state *state,
                               uint8_t *output, size_t output_size,
                               int channels)
{
    uint8_t head[19];
    uint8_t segment = 19;
    int header_type = 0x02;  /* First page */

    memcpy(head, "OpusHead", 8);
    head[8] = 1;                          /* Version */
    head[9] = channels;                   /* Channels */
    head[10] = state->preskip & 0xFF;
    head[11] = state->preskip >> 8;
    for (int i = 0; i < 4; ++i) head[12+i] = state->sample_rate >> (8*i);
    head[16] = 0;                         /* Output gain */
    head[17] = 0;
    head[18] = 0;                         /* Mapping family */

    return write_ogg_page(state, output, output_size,
                          &segment, 1, head, 19, 0, header_type);
}

/* Write OpusTags header */
static size_t write_opus_tags(struct ogg_mux_state *state,
                               uint8_t *output, size_t output_size)
{
    const char *vendor = "libtas";
    uint8_t tags[256];
    uint8_t segments[1];
    int vendor_len = strlen(vendor);
    int tags_len;

    memcpy(tags, "OpusTags", 8);
    tags[8] = vendor_len & 0xFF;
    tags[9] = (vendor_len >> 8) & 0xFF;
    tags[10] = (vendor_len >> 16) & 0xFF;
    tags[11] = (vendor_len >> 24) & 0xFF;
    memcpy(tags + 12, vendor, vendor_len);
    /* Tag count: 0 */
    tags[12 + vendor_len] = 0;
    tags[12 + vendor_len + 1] = 0;
    tags[12 + vendor_len + 2] = 0;
    tags[12 + vendor_len + 3] = 0;

    tags_len = 8 + 4 + vendor_len + 4;
    segments[0] = tags_len;

    return write_ogg_page(state, output, output_size,
                          segments, 1, tags, tags_len, 0, 0);
}

/* Process function for Ogg muxer */
static int ogg_mux_process(struct tas_base_op *op,
                           const uint8_t *input, size_t input_size,
                           uint8_t *output, size_t *output_size)
{
    struct ogg_mux_state *state = (struct ogg_mux_state *)op->state;
    if (!state || state->eos_written || !input_size || input_size > 1275)
        return -1;

    /* A call always consumes one packet. Emit both metadata pages with
     * the first packet instead of discarding the first two audio frames. */
    size_t used = 0;
    if (!state->headers_written) {
        used = write_opus_head(state, output, *output_size, op->fmt.channels);
        if (!used) return -1;
        size_t tags = write_opus_tags(state, output + used, *output_size - used);
        if (!tags) return -1;
        used += tags;
        state->headers_written = 1;
    }
    uint8_t segments[6];
    size_t full = input_size / 255;
    memset(segments, 255, full);
    segments[full] = input_size % 255;
    state->granule_pos += 48 * state->frame_ms;
    size_t data = write_ogg_page(state, output + used, *output_size - used,
                                 segments, full + 1, input, input_size,
                                 state->granule_pos, 0);
    if (!data) return -1;
    *output_size = used + data;
    state->packet_count++;
    return 0;
}

/* Write EOS page - call this before cleanup */
static int write_eos_page(struct tas_pipeline *p, struct ogg_mux_state *state,
                           uint8_t *output, size_t *output_size)
{
    size_t written;

    if (state->eos_written) {
        *output_size = 0;
        return 0;
    }

    if (state->encoder && state->packet_count) {
        /* Flush the encoder's lookahead. The final granule position trims
         * padding after the last real sample. Reuse the encoder workspace. */
        struct tas_base_op *enc = state->encoder;
        uint8_t *packet = p->scratch[state->packet_slot];
        uint8_t *padding = p->scratch[1 - state->packet_slot];
        if (*output_size < 1308 || !packet) return -1;
        memset(padding, 0, enc->frame_size * enc->fmt.channels * 2);
        size_t bytes = enc->data_size;
        int rc = enc->process(enc, padding, enc->frame_size * enc->fmt.channels * 2,
                              packet, &bytes);
        if (rc) return rc;
        uint8_t segments[6];
        size_t full = bytes / 255;
        memset(segments, 255, full);
        segments[full] = bytes % 255;
        written = write_ogg_page(state, output, *output_size, segments, full + 1,
                                 packet, bytes, state->granule_pos + state->preskip, 4);
    } else {
        written = write_ogg_page(state, output, *output_size, NULL, 0, NULL, 0,
                                 state->granule_pos, 4);
    }

    if (!written) return -1;
    *output_size = written;
    state->eos_written = 1;

    return 0;
}

int tas_add_ogg_mux(struct tas_pipeline *pipeline)
{
    if (pipeline && pipeline->arena) return -ENOTSUP;
    struct tas_base_op *op;
    struct ogg_mux_state *state;
    int serial;

    TAS_LOG_INFO("Adding Ogg muxer operation (self-implemented)\n");

    if (!pipeline || pipeline->fmt.fourcc != TAS_FMT_OPUS) return -EINVAL;
    if (pipeline->fmt.channels > 2 || !pipeline->fmt.frame_ms) return -ENOTSUP;

    /* Generate serial number using Zephyr uptime */
    serial = (int)(tas_ticks() & 0xFFFF);

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct ogg_mux_state *)tas_calloc(1, sizeof(struct ogg_mux_state));
    if (!state) {
        tas_free(op);
        return -1;
    }

#if TAS_CONFIG_ENABLE_OPUS
    if (pipeline->last_op && pipeline->last_op->type == TAS_OP_OPUS_ENC) {
        state->encoder = pipeline->last_op;
        for (struct tas_base_op *it = pipeline->first_op->next; it; it = it->next)
            if (!it->in_place) state->packet_slot ^= 1;
        state->preskip = tas_opus_preskip(state->encoder);
    }
#endif
    state->serial = serial;
    state->page_num = 0;
    state->packet_count = 0;
    state->headers_written = 0;
    state->eos_written = 0;
    state->sample_rate = pipeline->fmt.sample_rate;
    state->frame_ms = pipeline->fmt.frame_ms;
    state->granule_pos = 0;

    /* Setup operation */
    op->type = TAS_OP_OGG_MUX;
    op->fmt.fourcc = TAS_FMT_OGG;
    op->fmt.sample_rate = pipeline->fmt.sample_rate;
    op->fmt.channels = pipeline->fmt.channels;
    op->fmt.frame_ms = pipeline->fmt.frame_ms;
    op->state = state;
    op->process = ogg_mux_process;
    op->frame_size = 0;
    op->data_size = 1410;  /* OpusHead + tags + one 1275-byte packet and its page */

    if (state->encoder) {
        size_t pcm = state->encoder->frame_size * state->encoder->fmt.channels * 2;
        if (pcm > op->data_size) op->data_size = pcm;
    }

    TAS_LOG_MEM("Ogg mux: state struct = %zu bytes\n", sizeof(*state));
    TAS_LOG_MEM("Ogg mux: no libogg dependency (self-implemented)\n");

    tas_append(pipeline, op);
    return 0;
}

/* Public API to finalize Ogg stream (write EOS) */
int tas_ogg_finalize(struct tas_pipeline *pipeline,
                     uint8_t *output, size_t *output_size)
{
    struct tas_base_op *op;

    if (!pipeline || !output || !output_size) {
        return -1;
    }

    /* Find the Ogg muxer operation */
    for (op = pipeline->first_op; op; op = op->next) {
        if (op->type == TAS_OP_OGG_MUX) {
            struct ogg_mux_state *state = (struct ogg_mux_state *)op->state;
            return write_eos_page(pipeline, state, output, output_size);
        }
    }

    return -1;
}
