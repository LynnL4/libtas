/**
 * @file op_ogg_mux.c
 * @brief Ogg muxer operation (Opus in Ogg) - Self-implemented, no libogg dependency
 *
 * Memory: ~1 KB (Ogg page headers and state)
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/config.h>
#include <tas/log.h>
#include <zephyr/kernel.h>
#include <string.h>
#include <zephyr/sys/timeutil.h>

/* Ogg page constants */
#define OGG_PAGE_HEADER_SIZE 27
#define OGG_MAX_SEGMENTS 255

/* Ogg muxer state */
struct ogg_mux_state {
    int serial;
    int page_num;
    int packet_count;
    int headers_written;
    int eos_written;
    int sample_rate;         /* Input sample rate for granulepos calculation */
    int frame_ms;            /* Frame size in ms */
    int64_t granule_pos;     /* Current granule position */
};

/* CRC table from libogg (non-reflected CRC-32, polynomial 0x04C11DB7) */
static const uint32_t crc_lookup[8][256]={
{0x00000000,0x04c11db7,0x09823b6e,0x0d4326d9,0x130476dc,0x17c56b6b,0x1a864db2,0x1e475005,
 0x2608edb8,0x22c9f00f,0x2f8ad6d6,0x2b4bcb61,0x350c9b64,0x31cd86d3,0x3c8ea00a,0x384fbdbd,
 0x4c11db70,0x48d0c6c7,0x4593e01e,0x4152fda9,0x5f15adac,0x5bd4b01b,0x569796c2,0x52568b75,
 0x6a1936c8,0x6ed82b7f,0x639b0da6,0x675a1011,0x791d4014,0x7ddc5da3,0x709f7b7a,0x745e66cd,
 0x9823b6e0,0x9ce2ab57,0x91a18d8e,0x95609039,0x8b27c03c,0x8fe6dd8b,0x82a5fb52,0x8664e6e5,
 0xbe2b5b58,0xbaea46ef,0xb7a96036,0xb3687d81,0xad2f2d84,0xa9ee3033,0xa4ad16ea,0xa06c0b5d,
 0xd4326d90,0xd0f37027,0xddb056fe,0xd9714b49,0xc7361b4c,0xc3f706fb,0xceb42022,0xca753d95,
 0xf23a8028,0xf6fb9d9f,0xfbb8bb46,0xff79a6f1,0xe13ef6f4,0xe5ffeb43,0xe8bccd9a,0xec7dd02d,
 0x34867077,0x30476dc0,0x3d044b19,0x39c556ae,0x278206ab,0x23431b1c,0x2e003dc5,0x2ac12072,
 0x128e9dcf,0x164f8078,0x1b0ca6a1,0x1fcdbb16,0x018aeb13,0x054bf6a4,0x0808d07d,0x0cc9cdca,
 0x7897ab07,0x7c56b6b0,0x71159069,0x75d48dde,0x6b93dddb,0x6f52c06c,0x6211e6b5,0x66d0fb02,
 0x5e9f46bf,0x5a5e5b08,0x571d7dd1,0x53dc6066,0x4d9b3063,0x495a2dd4,0x44190b0d,0x40d816ba,
 0xaca5c697,0xa864db20,0xa527fdf9,0xa1e6e04e,0xbfa1b04b,0xbb60adfc,0xb6238b25,0xb2e29692,
 0x8aad2b2f,0x8e6c3698,0x832f1041,0x87ee0df6,0x99a95df3,0x9d684044,0x902b669d,0x94ea7b2a,
 0xe0b41de7,0xe4750050,0xe9362689,0xedf73b3e,0xf3b06b3b,0xf771768c,0xfa325055,0xfef34de2,
 0xc6bcf05f,0xc27dede8,0xcf3ecb31,0xcbffd686,0xd5b88683,0xd1799b34,0xdc3abded,0xd8fba05a,
 0x690ce0ee,0x6dcdfd59,0x608edb80,0x644fc637,0x7a089632,0x7ec98b85,0x738aad5c,0x774bb0eb,
 0x4f040d56,0x4bc510e1,0x46863638,0x42472b8f,0x5c007b8a,0x58c1663d,0x558240e4,0x51435d53,
 0x251d3b9e,0x21dc2629,0x2c9f00f0,0x285e1d47,0x36194d42,0x32d850f5,0x3f9b762c,0x3b5a6b9b,
 0x0315d626,0x07d4cb91,0x0a97ed48,0x0e56f0ff,0x1011a0fa,0x14d0bd4d,0x19939b94,0x1d528623,
 0xf12f560e,0xf5ee4bb9,0xf8ad6d60,0xfc6c70d7,0xe22b20d2,0xe6ea3d65,0xeba91bbc,0xef68060b,
 0xd727bbb6,0xd3e6a601,0xdea580d8,0xda649d6f,0xc423cd6a,0xc0e2d0dd,0xcda1f604,0xc960ebb3,
 0xbd3e8d7e,0xb9ff90c9,0xb4bcb610,0xb07daba7,0xae3afba2,0xaafbe615,0xa7b8c0cc,0xa379dd7b,
 0x9b3660c6,0x9ff77d71,0x92b45ba8,0x9675461f,0x8832161a,0x8cf30bad,0x81b02d74,0x857130c3,
 0x5d8a9099,0x594b8d2e,0x5408abf7,0x50c9b640,0x4e8ee645,0x4a4ffbf2,0x470cdd2b,0x43cdc09c,
 0x7b827d21,0x7f436096,0x7200464f,0x76c15bf8,0x68860bfd,0x6c47164a,0x61043093,0x65c52d24,
 0x119b4be9,0x155a565e,0x18197087,0x1cd86d30,0x029f3d35,0x065e2082,0x0b1d065b,0x0fdc1bec,
 0x3793a651,0x3352bbe6,0x3e119d3f,0x3ad08088,0x2497d08d,0x2056cd3a,0x2d15ebe3,0x29d4f654,
 0xc5a92679,0xc1683bce,0xcc2b1d17,0xc8ea00a0,0xd6ad50a5,0xd26c4d12,0xdf2f6bcb,0xdbee767c,
 0xe3a1cbc1,0xe760d676,0xea23f0af,0xeee2ed18,0xf0a5bd1d,0xf464a0aa,0xf9278673,0xfde69bc4,
 0x89b8fd09,0x8d79e0be,0x803ac667,0x84fbdbd0,0x9abc8bd5,0x9e7d9662,0x933eb0bb,0x97ffad0c,
 0xafb010b1,0xab710d06,0xa6322bdf,0xa2f33668,0xbcb4666d,0xb8757bda,0xb5365d03,0xb1f740b4},
{0x00000000,0xd219c1dc,0xa0f29e0f,0x72eb5fd3,0x452421a9,0x973de075,0xe5d6bfa6,0x37cf7e7a,
 0x8a484352,0x5851828e,0x2abadd5d,0xf8a31c81,0xcf6c62fb,0x1d75a327,0x6f9efcf4,0xbd873d28,
 0x10519b13,0xc2485acf,0xb0a3051c,0x62bac4c0,0x5575baba,0x876c7b66,0xf58724b5,0x279ee569,
 0x9a19d841,0x4800199d,0x3aeb464e,0xe8f28792,0xdf3df9e8,0x0d243834,0x7fcf67e7,0xadd6a63b,
 0x20a33626,0xf2baf7fa,0x8051a829,0x524869f5,0x6587178f,0xb79ed653,0xc5758980,0x176c485c,
 0xaaeb7574,0x78f2b4a8,0x0a19eb7b,0xd8002aa7,0xefcf54dd,0x3dd69501,0x4f3dcad2,0x9d240b0e,
 0x30f2ad35,0xe2eb6ce9,0x9000333a,0x4219f2e6,0x75d68c9c,0xa7cf4d40,0xd5241293,0x073dd34f,
 0xbabaee67,0x68a32fbb,0x1a487068,0xc851b1b4,0xff9ecfce,0x2d870e12,0x5f6c51c1,0x8d75901d},
{0x00000000,0x6b901122,0xd6202244,0xbdb03366,0x5e99869d,0x350997bf,0x88b9a4d9,0xe329b5fb,
 0xbc1b0d3a,0xd78b1c18,0x6a3b2f7e,0x01ab3f5c,0xe2828aa7,0x89129b85,0x34a2a8e3,0x5f32b9c1,
 0x78361a74,0x13a60b56,0xae163830,0xc5862912,0x26af9ce9,0x4d3f8dcb,0xf08fbead,0x9b1faf8f,
 0xc42d174e,0xafbd066c,0x120d310a,0x799d2028,0x9ab495d3,0xf12484f1,0x4c94b797,0x2704a6b5,
 0xf06c34e8,0x9bfc25ca,0x264c16ac,0x4ddc078e,0xaef5b275,0xc565a357,0x78d59031,0x13458113,
 0x4c7739d2,0x23e728f0,0x9e571b96,0xf5c70ab4,0x16eebf4f,0x7d7eae6d,0xc0ce990b,0xab5e8829,
 0x885a2e9c,0xe3ca3fbe,0x5e7a08d8,0x35ea19ba,0xd6c3ac41,0xbd53bd63,0x00e38e05,0x6b739f27,
 0x344127e6,0x5fd136c4,0xe26101a2,0x89f11080,0x6ad8a57b,0x0148b459,0xbcf8873f,0xd768961d},
{0x00000000,0x88a66008,0x104cc010,0x98eaa018,0x20998020,0xa83fe028,0x30d55030,0xb8713038,
 0x41330040,0xc9956048,0x517f5050,0xd9d93058,0x41aa1060,0xc90c7068,0x51e66070,0xd9400078,
 0x82660080,0x0ac06088,0x922aa090,0x1a8cc098,0x82ff90a0,0x0a59f0a8,0x92b330b0,0x1a1750b8,
 0xc33050c0,0x4b9630c8,0xd37cd0d0,0x4bdab0d8,0xd3a990e0,0x5b0ff0e8,0xc3e510f0,0x4b4370f8,
 0x04cc0100,0x8c6a6108,0x1480a110,0x9c26c118,0x04559020,0x8cf3f028,0x1419d030,0x9cbfb038,
 0x45ff0140,0xcd596148,0x57b3150,0xdf157558,0x4766160,0xcf276268,0x57cd5270,0xdf6b3278,
 0x86aa0180,0x0e0c6188,0x96e6a190,0x0e40c198,0x863390a0,0x0e95f0a8,0x967fb0b0,0x1ed9d0b8,
 0xc7f015c0,0x4f5675c8,0xd7bc95d0,0x4f1af5d8,0xd76985e0,0x5fcfe5e8,0xc725d5f0,0x4f83b5f8},
{0x00000000,0x493c7f4e,0x9278fe9c,0xdb4481d2,0x25f1fd38,0x6ccd8276,0xb78903a4,0xfeb57cea,
 0x4be3fa70,0x02df853e,0x979b04ec,0xdea77ba2,0x24120548,0x6d2e7a06,0xb66afb94,0xff5674da,
 0x97c7f4e0,0xdefb8bae,0x05bf0a7c,0x4c837532,0xb6362bd8,0xff0a5496,0x644ed544,0x2d72aa0a,
 0xdc240e90,0x951871de,0x0e5cf00c,0x47608f42,0xbdd5f1a8,0xf4e98ee6,0x6ead0f34,0x27c1707a,
 0x2f8fe9c1,0x66b3968f,0xbdf7175d,0xf4cb6813,0x0a7ee6f9,0x434299b7,0xd8061865,0x913a672b,
 0x646c13b1,0x2d506cff,0xb614ed2d,0xff289263,0x059de889,0x4ca197c7,0xd7e51615,0x9ed9695b,
 0xb8481d21,0xf174626f,0x6a30e3bd,0x230c9cf3,0xd9b9e819,0x90859757,0x0bc11685,0x42fd69cb,
 0xf3ab3db1,0xba9742ff,0x71d3c32d,0x38efbc63,0xc25a3689,0x8b6649c7,0x0022c815,0x491eb75b},
{0x00000000,0x92f839d1,0xa55145a3,0x37a97c72,0x4aa28b46,0xd85ab297,0xefb3cee5,0x7d4be734,
 0x9545168c,0x07bd2f5d,0x3014532f,0xa2ec6afe,0xdfe789ca,0x4d1fb01b,0x7ab6cc69,0xe85ef5b8,
 0x328a2d19,0xa07214c8,0x97db68ba,0x052351b,0x78d8b65f,0xea208f8e,0xdd89f3fc,0x4f71ca2d,
 0xa7cf3895,0x35370144,0x029e7d36,0x906644e7,0xed9da3d3,0x7f659a02,0x48cce670,0xda34dfa1,
 0x65145a32,0xf7ec63e3,0xc0451f91,0x52bd2640,0x2f46d174,0xbdbee8a5,0x8a1794d7,0x18efad06,
 0xf0514cbe,0x62a9756f,0x5500091d,0xc7f830cc,0xba03d7f8,0x28fbee29,0x1f52925b,0x8daaab8a,
 0x579e772b,0xc5664efa,0xf2cf3288,0x60370b59,0x1dccfc6d,0x8f34d4bc,0xb89da8ce,0x2a65911f,
 0xc23b64a7,0x50c35d76,0x676a2104,0xf59218d5,0x8869ffe1,0x1a91c630,0x2d28ba42,0xbfd08393},
{0x00000000,0x24c6628f,0x498cc51e,0x6d4aa791,0x93198a3c,0xb7dfe8b3,0xda954f22,0xfe532dad,
 0x26331479,0x02f576f6,0x6fbf2167,0x4b7943e8,0xb52a6e45,0x91ec0cca,0xfca6ab5b,0xd860c9d4,
 0x4c6628f3,0x68a04a7c,0x05eaeded,0x212c8c62,0xcf7fe19d,0xebb98312,0x86f32483,0xa235460c,
 0x6a553c8a,0x4e935f05,0x23d9f894,0x071f9a1b,0xf94cb7e6,0xdd8ad569,0xb0c072f8,0x94061077,
 0x98cc51e7,0xbc0a3368,0xd14094f9,0xf586f676,0x0bd5db8b,0x2f13b904,0x42594e95,0x669f2c1a,
 0xbeff459e,0x9a392711,0xf7732080,0xd3b5420f,0x2fe66ff2,0x0b200d7d,0x666aa0ec,0x42acc263,
 0xd4aa7914,0xf06c1b9b,0x9d26bc0a,0xb9e0de85,0x47b3f378,0x637591f7,0x0e3f3666,0x2af954e9,
 0xc2996d3d,0xe65f0fb2,0x8b15a823,0xafd3caac,0x5180e751,0x754685de,0x180c224f,0x3cca40c0},
{0x00000000,0x12f7bb8f,0x25ef771e,0x3718cc91,0x4bdeee3c,0x592955b3,0x6e319922,0x7cc622ad,
 0x97bddc79,0x854a67f6,0xb252ab67,0xa0a510e8,0xdc633245,0xce9489ca,0xf98c455b,0xeb7bfed4,
 0x367bfbf3,0x248c407c,0x13948ced,0x01633762,0x7fa515cf,0x6d52ae40,0x5a4a62d1,0x48bdd95e,
 0xa1c6378a,0xb3318c05,0x84294094,0x96defb1b,0xea18d9b6,0xf8ef6239,0xcff7aea8,0xdd001527,
 0x6cf7f7e7,0x7e004c68,0x491880f9,0x5fef3b76,0x232919db,0x31dea254,0x06c66ec5,0x1431d54a,
 0xff4a2b9e,0xedbd9011,0xdaa55c80,0xcc52e70f,0xb094c5a2,0xa2637e2d,0x957bb2bc,0x878c0933,
 0x5a8c0c14,0x487bb79b,0x7f637b0a,0x6d94c085,0x1152e228,0x03a559a7,0x34bd9536,0x264a2eb9,
 0xcb31e36d,0xd9c658e2,0xeede9473,0xfc292ffc,0x80ef0d51,0x9218b6de,0xa5007a4f,0xb707c1c0}
};

/* Calculate CRC using libogg's exact algorithm */
static uint32_t update_crc(uint32_t crc, unsigned char *buffer, int size)
{
    while (size--) {
        crc = (crc << 8) ^ crc_lookup[0][((crc >> 24) & 0xff) ^ *buffer++];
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
    memcpy(page_data + OGG_PAGE_HEADER_SIZE, segments, num_segments);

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
    head[10] = 312 & 0xFF;                /* Preskip (6.5ms @ 48kHz) */
    head[11] = (312 >> 8) & 0xFF;
    head[12] = 48000 & 0xFF;              /* Sample rate (always 48kHz for Opus) */
    head[13] = (48000 >> 8) & 0xFF;
    head[14] = (48000 >> 16) & 0xFF;
    head[15] = (48000 >> 24) & 0xFF;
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
    uint8_t segments[2];
    int num_segments;
    int samples_per_frame;
    size_t written;

    if (!state) {
        return -1;
    }

    /* Write headers first */
    if (!state->headers_written) {
        written = write_opus_head(state, output, *output_size, op->fmt.channels);
        if (written > 0) {
            *output_size = written;
            state->headers_written = 1;
            TAS_LOG_INFO("Ogg: wrote OpusHead header\n");
            return 0;
        }
        return -1;
    }

    /* Check if we still need to write tags */
    if (state->headers_written == 1) {
        written = write_opus_tags(state, output, *output_size);
        if (written > 0) {
            *output_size = written;
            state->headers_written = 2;
            TAS_LOG_INFO("Ogg: wrote OpusTags header\n");
            return 0;
        }
        return -1;
    }

    /* Calculate granulepos: convert samples to 48kHz units per Opus spec */
    samples_per_frame = (state->sample_rate * state->frame_ms / 1000);
    state->granule_pos += (int64_t)samples_per_frame * 48000 / state->sample_rate;

    /* Calculate segments for Opus data */
    if (input_size < 255) {
        segments[0] = input_size;
        num_segments = 1;
    } else {
        segments[0] = 255;
        segments[1] = input_size - 255;
        num_segments = 2;
    }

    /* Write data page */
    written = write_ogg_page(state, output, *output_size,
                              segments, num_segments,
                              input, input_size,
                              state->granule_pos, 0);

    if (written == 0) {
        TAS_LOG_DEBUG("Ogg: no space for page\n");
        return -1;
    }

    *output_size = written;
    state->packet_count++;

    return 0;
}

/* Write EOS page - call this before cleanup */
static int write_eos_page(struct ogg_mux_state *state,
                           uint8_t *output, size_t *output_size)
{
    size_t written;

    if (state->eos_written) {
        *output_size = 0;
        return 0;
    }

    /* Write empty EOS page with final granulepos */
    written = write_ogg_page(state, output, *output_size,
                              NULL, 0, NULL, 0,
                              state->granule_pos, 0x04);  /* EOS flag */

    if (written > 0) {
        TAS_LOG_INFO("Ogg: wrote EOS page %zu bytes\n", written);
    }

    *output_size = written;
    state->eos_written = 1;

    return 0;
}

/* Cleanup function */
static void ogg_mux_cleanup(struct tas_base_op *op)
{
    struct ogg_mux_state *state;

    if (!op || !op->state) {
        return;
    }

    state = (struct ogg_mux_state *)op->state;

    TAS_LOG_MEM("Ogg mux: freed state (%zu bytes)\n", sizeof(*state));
    k_free(op->state);
    op->state = NULL;
}

int tas_add_ogg_mux(struct tas_pipeline *pipeline)
{
    struct tas_base_op *op;
    struct ogg_mux_state *state;
    int serial;

    TAS_LOG_INFO("Adding Ogg muxer operation (self-implemented)\n");

    if (!pipeline) {
        return -1;
    }

    /* Generate serial number using Zephyr uptime */
    serial = (int)(k_uptime_get() & 0xFFFF);

    /* Create operation */
    op = (struct tas_base_op *)k_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct ogg_mux_state *)k_calloc(1, sizeof(struct ogg_mux_state));
    if (!state) {
        k_free(op);
        return -1;
    }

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
    op->cleanup = ogg_mux_cleanup;
    op->frame_size = 0;
    op->data_size = 8192;  /* Max Ogg page size */

    TAS_LOG_MEM("Ogg mux: state struct = %zu bytes\n", sizeof(*state));
    TAS_LOG_MEM("Ogg mux: no libogg dependency (self-implemented)\n");

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    /* Update pipeline format */
    pipeline->fmt = op->fmt;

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
            return write_eos_page(state, output, output_size);
        }
    }

    return -1;
}
