/**
 * @file op_opus_enc.c
 * @brief Opus encoder operation
 *
 * Memory (16kHz, mono/stereo, 20ms):
 *   - State buffer: ~40-45 KB (Opus encoder, single encoder handles both channels)
 *   - Working buffer: 1280 bytes (stack, mono) / 2560 bytes (stereo)
 *   Total: ~42 KB (mono), ~45 KB (stereo)
 *
 * Memory (16kHz, mono/stereo, 10ms):
 *   - State buffer: ~20-25 KB
 *   - Working buffer: 640 bytes (mono) / 1280 bytes (stereo)
 *   Total: ~21 KB (mono), ~25 KB (stereo)
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/config.h>
#include <tas/log.h>
#include <string.h>

/* Opus includes */
#if TAS_CONFIG_ENABLE_OPUS
#include <opus/opus.h>
#else
/* Define constants when Opus is not available */
#define OPUS_APPLICATION_VOIP  2048
#define OPUS_APPLICATION_AUDIO  2049
#define OPUS_APPLICATION_LOWDELAY 2051
#define OPUS_SET_BITRATE(x)     4002
#define OPUS_SET_COMPLEXITY(x)  4010
#define OPUS_SET_MAX_BANDWIDTH(x) 4008
#define OPUS_SET_SIGNAL(x)      4024
#define OPUS_SET_VBR(x)         4006
#define OPUS_BANDWIDTH_NARROWBAND  1101
#define OPUS_BANDWIDTH_MEDIUMBAND  1102
#define OPUS_BANDWIDTH_WIDEBAND   1103
#define OPUS_BANDWIDTH_SUPERWIDEBAND 1104
#define OPUS_BANDWIDTH_FULLBAND  1105
#define OPUS_SIGNAL_VOICE    3001
#define OPUS_SIGNAL_MUSIC    3002
#endif

/* Opus encoder state */
struct opus_enc_state {
#if TAS_CONFIG_ENABLE_OPUS
    OpusEncoder *enc;
#endif
    int bitrate;
    int frame_size;
    int sample_rate;
    int channels;
    int application;  /* VOIP, AUDIO, LOW_DELAY */
};

/* Process function for Opus encoder */
static int opus_enc_process(struct tas_base_op *op,
                            const uint8_t *input, size_t input_size,
                            uint8_t *output, size_t *output_size)
{
    struct opus_enc_state *state = (struct opus_enc_state *)op->state;
    int encoded_bytes;

    if (!state) {
        return -1;
    }

#if TAS_CONFIG_ENABLE_OPUS
    if (!state->enc) {
        return -1;
    }

    /* Encode PCM to Opus */
    encoded_bytes = opus_encode(state->enc,
                                 (const int16_t *)input,
                                 state->frame_size,
                                 output,
                                 *output_size);

    if (encoded_bytes < 0) {
        TAS_LOG_ERROR("Opus encode failed: %s\n", opus_strerror(encoded_bytes));
        return -1;
    }

    *output_size = encoded_bytes;

    TAS_LOG_DEBUG("Opus: encoded %d bytes\n", encoded_bytes);

#else
    /* Passthrough if Opus disabled */
    memcpy(output, input, input_size);
    *output_size = input_size;
#endif

    return 0;
}

/* Cleanup function */
static void opus_enc_cleanup(struct tas_base_op *op)
{
    struct opus_enc_state *state;

    if (!op || !op->state) {
        return;
    }

    state = (struct opus_enc_state *)op->state;

#if TAS_CONFIG_ENABLE_OPUS
    if (state->enc) {
        opus_encoder_destroy(state->enc);
    }
#endif

    TAS_LOG_MEM("Opus enc: freed state (%zu bytes)\n", sizeof(*state));
    tas_free(op->state);
    op->state = NULL;
}

int tas_add_opus_enc(struct tas_pipeline *pipeline, int bitrate)
{
    struct tas_base_op *op;
    struct opus_enc_state *state;
    int frame_size;
    int max_output_bytes;
    int error;

    TAS_LOG_INFO("Adding Opus encoder operation: bitrate=%d bps\n", bitrate);

    if (!pipeline) {
        return -1;
    }

    /* Calculate frame size */
    frame_size = (pipeline->fmt.sample_rate * pipeline->fmt.frame_ms / 1000);

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct opus_enc_state *)tas_calloc(1, sizeof(struct opus_enc_state));
    if (!state) {
        tas_free(op);
        return -1;
    }

    state->bitrate = bitrate;
    state->frame_size = frame_size;
    state->sample_rate = pipeline->fmt.sample_rate;
    state->channels = pipeline->fmt.channels;
    state->application = OPUS_APPLICATION_VOIP;

#if TAS_CONFIG_ENABLE_OPUS
    /* Create Opus encoder at input sample rate */
    /* Opus supports 8, 12, 16, 24, 48 kHz */
    state->enc = opus_encoder_create(state->sample_rate,
                                     state->channels,
                                     state->application,
                                     &error);
    if (!state->enc) {
        TAS_LOG_ERROR("Failed to create Opus encoder: %s\n",
                      opus_strerror(error));
        tas_free(state);
        tas_free(op);
        return -1;
    }

    /* Set bitrate */
    if (bitrate > 0) {
        opus_encoder_ctl(state->enc, OPUS_SET_BITRATE(bitrate));
    }

    /* Set complexity (0-10, default is best quality) */
    /* For MCU, we might want to lower this */
    int complexity = 5;  /* Medium complexity */
    opus_encoder_ctl(state->enc, OPUS_SET_COMPLEXITY(complexity));

    /* Set signal type */
    int signal = OPUS_SIGNAL_VOICE;
    opus_encoder_ctl(state->enc, OPUS_SET_SIGNAL(signal));

    /* Calculate max output size */
    /* Opus max output is 1275 bytes per frame */
    max_output_bytes = 1275;

    /* Memory calculation */
    /* Opus encoder uses approximately:
     * - 40-60 KB for encoder state
     * - Depends on complexity, frame size
     */

    TAS_LOG_MEM("Opus enc: encoder state ~40 KB (48kHz)\n");
    TAS_LOG_MEM("Opus enc: max output = %d bytes\n", max_output_bytes);

#else
    (void)error;
    (void)max_output_bytes;
#endif

    /* Setup operation */
    op->type = TAS_OP_OPUS_ENC;
    op->fmt.fourcc = TAS_FMT_OPUS;
    op->fmt.sample_rate = 48000;  /* Opus always 48kHz */
    op->fmt.channels = state->channels;
    op->fmt.frame_ms = pipeline->fmt.frame_ms;
    op->state = state;
    op->process = opus_enc_process;
    op->cleanup = opus_enc_cleanup;
    op->frame_size = frame_size;
    op->data_size = 1275;  /* Max Opus frame size */

    TAS_LOG_MEM("Opus enc: state struct = %zu bytes\n", sizeof(*state));
    TAS_LOG_MEM("Opus enc: working buffer = %d bytes\n", frame_size * 2);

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

/* Additional Opus encoder controls */

/* Set bitrate */
int tas_opus_enc_set_bitrate(struct tas_pipeline *pipeline, int bitrate)
{
#if TAS_CONFIG_ENABLE_OPUS
    struct tas_base_op *op;

    if (!pipeline) return -1;

    for (op = pipeline->first_op; op; op = op->next) {
        if (op->type == TAS_OP_OPUS_ENC && op->state) {
            struct opus_enc_state *state = (struct opus_enc_state *)op->state;
            if (state->enc) {
                opus_encoder_ctl(state->enc, OPUS_SET_BITRATE(bitrate));
                state->bitrate = bitrate;
                TAS_LOG_INFO("Opus enc: bitrate set to %d bps\n", bitrate);
                return 0;
            }
        }
    }
#endif
    return -1;
}

/* Set complexity (0-10, lower = faster, higher = better quality) */
int tas_opus_enc_set_complexity(struct tas_pipeline *pipeline, int complexity)
{
#if TAS_CONFIG_ENABLE_OPUS
    struct tas_base_op *op;

    if (!pipeline || complexity < 0 || complexity > 10) return -1;

    for (op = pipeline->first_op; op; op = op->next) {
        if (op->type == TAS_OP_OPUS_ENC && op->state) {
            struct opus_enc_state *state = (struct opus_enc_state *)op->state;
            if (state->enc) {
                opus_encoder_ctl(state->enc, OPUS_SET_COMPLEXITY(complexity));
                TAS_LOG_INFO("Opus enc: complexity set to %d\n", complexity);
                return 0;
            }
        }
    }
#endif
    return -1;
}

/* Set maximum bandwidth */
int tas_opus_enc_set_max_bandwidth(struct tas_pipeline *pipeline, int bandwidth)
{
#if TAS_CONFIG_ENABLE_OPUS
    struct tas_base_op *op;

    if (!pipeline) return -1;

    for (op = pipeline->first_op; op; op = op->next) {
        if (op->type == TAS_OP_OPUS_ENC && op->state) {
            struct opus_enc_state *state = (struct opus_enc_state *)op->state;
            if (state->enc) {
                opus_encoder_ctl(state->enc, OPUS_SET_MAX_BANDWIDTH(bandwidth));
                TAS_LOG_INFO("Opus enc: max bandwidth set to %d\n", bandwidth);
                return 0;
            }
        }
    }
#endif
    return -1;
}

/* Enable/disable VBR (Variable Bit Rate) */
int tas_opus_enc_set_vbr(struct tas_pipeline *pipeline, int enable)
{
#if TAS_CONFIG_ENABLE_OPUS
    struct tas_base_op *op;

    if (!pipeline) return -1;

    for (op = pipeline->first_op; op; op = op->next) {
        if (op->type == TAS_OP_OPUS_ENC && op->state) {
            struct opus_enc_state *state = (struct opus_enc_state *)op->state;
            if (state->enc) {
                opus_encoder_ctl(state->enc, OPUS_SET_VBR(enable));
                TAS_LOG_INFO("Opus enc: VBR %s\n", enable ? "enabled" : "disabled");
                return 0;
            }
        }
    }
#endif
    return -1;
}
