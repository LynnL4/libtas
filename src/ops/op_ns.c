/**
 * @file op_ns.c
 * @brief Noise suppression operation (SpeexDSP)
 *
 * Memory (16kHz, mono, 20ms): ~42 KB
 * Memory (16kHz, stereo -> mono downmix, 20ms): ~42 KB
 *
 * Stereo Mode:
 *   When input is stereo, NS automatically downmixes to mono for processing,
 *   then duplicates the output to both channels. This saves ~40KB memory.
 */

#include <tas/operation.h>
#include <tas/pipeline.h>
#include <tas/config.h>
#include <tas/log.h>
#include <string.h>

/* SpeexDSP includes */
#if TAS_CONFIG_ENABLE_NS
#include <speex/speex_preprocess.h>
#endif

/* NS operation state */
struct ns_state {
#if TAS_CONFIG_ENABLE_NS
    SpeexPreprocessState *st_left;
    SpeexPreprocessState *st_right;
#endif
    int quality;
    int max_noise;
    int frame_size;
    int sample_rate;
    int channels;
};

/* Process function for NS operation */
static int ns_process(struct tas_base_op *op,
                      const uint8_t *input, size_t input_size,
                      uint8_t *output, size_t *output_size)
{
    struct ns_state *state = (struct ns_state *)op->state;
    int ret;

    if (!state) {
        return -1;
    }

#if TAS_CONFIG_ENABLE_NS
    /* Copy input to output (NS processes in-place) */
    memcpy(output, input, input_size);
    *output_size = input_size;

    if (state->channels == 1) {
        /* Mono: process single channel */
        if (state->st_left) {
            ret = speex_preprocess_run(state->st_left, (int16_t *)output);
            (void)ret;
        }
    } else {
        /* Stereo: downmix to mono, process, then duplicate to both channels */
        /* This saves ~40KB by using only one NS state */
        int16_t *pcm = (int16_t *)output;
        int samples = input_size / 4;  /* 2 channels * 2 bytes */
        int i;
        int16_t mono[320];
        int16_t processed_sample;

        /* Limit samples per frame */
        if (samples > 320) samples = 320;

        /* Downmix: (L + R) / 2 */
        for (i = 0; i < samples; i++) {
            mono[i] = (pcm[i * 2] + pcm[i * 2 + 1]) / 2;
        }

        /* Process mono */
        if (state->st_left) {
            ret = speex_preprocess_run(state->st_left, mono);
            (void)ret;
        }

        /* Duplicate processed mono to both channels (stereo output) */
        for (i = 0; i < samples; i++) {
            processed_sample = mono[i];
            pcm[i * 2] = processed_sample;
            pcm[i * 2 + 1] = processed_sample;
        }
    }

#else
    /* Passthrough if NS disabled */
    memcpy(output, input, input_size);
    *output_size = input_size;
#endif

    return 0;
}

/* Cleanup function */
static void ns_cleanup(struct tas_base_op *op)
{
    struct ns_state *state;

    if (!op || !op->state) {
        return;
    }

    state = (struct ns_state *)op->state;

#if TAS_CONFIG_ENABLE_NS
    if (state->st_left) {
        speex_preprocess_state_destroy(state->st_left);
    }
    if (state->st_right) {
        speex_preprocess_state_destroy(state->st_right);
    }
#endif

    TAS_LOG_MEM("NS: freed state (%zu bytes)\n", sizeof(*state));
    tas_free(op->state);
    op->state = NULL;
}

int tas_add_ns(struct tas_pipeline *pipeline, int quality, int max_noise)
{
    struct tas_base_op *op;
    struct ns_state *state;
    int frame_size;

#if TAS_CONFIG_ENABLE_NS
    int i;
#endif

    TAS_LOG_INFO("Adding NS operation: quality=%d, max_noise=%d dB\n", quality, max_noise);

    if (!pipeline) {
        return -1;
    }

    /* Calculate frame size (per channel) */
    frame_size = (pipeline->fmt.sample_rate * pipeline->fmt.frame_ms / 1000);

    /* Create operation */
    op = (struct tas_base_op *)tas_calloc(1, sizeof(struct tas_base_op));
    if (!op) {
        return -1;
    }

    /* Create state */
    state = (struct ns_state *)tas_calloc(1, sizeof(struct ns_state));
    if (!state) {
        tas_free(op);
        return -1;
    }

    state->quality = quality;
    state->max_noise = max_noise;
    state->frame_size = frame_size;
    state->sample_rate = pipeline->fmt.sample_rate;
    state->channels = pipeline->fmt.channels;

#if TAS_CONFIG_ENABLE_NS
    /* Create single SpeexDSP state */
    /* For stereo, we downmix to mono for NS processing, then duplicate to output */
    state->st_left = speex_preprocess_state_init(frame_size, state->sample_rate);
    if (!state->st_left) {
        TAS_LOG_ERROR("Failed to initialize SpeexDSP NS\n");
        tas_free(state);
        tas_free(op);
        return -1;
    }
    state->st_right = NULL;  /* Not needed - downmix stereo to mono */

    if (state->channels == 2) {
        TAS_LOG_INFO("NS: Stereo input -> downmix to mono for NS processing\n");
        TAS_LOG_MEM("NS: SpeexDSP state ~40 KB (mono processing)\n");
    } else {
        TAS_LOG_MEM("NS: SpeexDSP state ~40 KB (%d kHz, mono, %dms)\n",
                    state->sample_rate / 1000, pipeline->fmt.frame_ms);
    }

    /* Set NS parameters */
    speex_preprocess_ctl(state->st_left, SPEEX_PREPROCESS_SET_NOISE_SUPPRESS,
                         &max_noise);
    speex_preprocess_ctl(state->st_left, SPEEX_PREPROCESS_SET_DENOISE,
                         &quality);

    /* Default: disable AGC, VAD, dereverb (they can be enabled separately) */
    i = 0;
    speex_preprocess_ctl(state->st_left, SPEEX_PREPROCESS_SET_AGC, &i);
    speex_preprocess_ctl(state->st_left, SPEEX_PREPROCESS_SET_VAD, &i);
    speex_preprocess_ctl(state->st_left, SPEEX_PREPROCESS_SET_DEREVERB, &i);

    TAS_LOG_MEM("NS: working buffer = %d bytes (mono downmix buffer)\n", frame_size * 2);
    TAS_LOG_MEM("NS: state struct = %zu bytes\n", sizeof(*state));
#endif

    /* Setup operation */
    op->type = TAS_OP_NS;
    op->fmt = pipeline->fmt;
    op->state = state;
    op->process = ns_process;
    op->cleanup = ns_cleanup;
    op->frame_size = frame_size;
    op->data_size = frame_size * state->channels * 2;

    /* Add to pipeline */
    if (pipeline->last_op) {
        pipeline->last_op->next = op;
    } else {
        pipeline->first_op = op;
    }
    pipeline->last_op = op;

    return 0;
}

/* Helper functions to control NS features */
int tas_ns_set_agc(struct tas_pipeline *pipeline, int enable, int target_level, int max_gain)
{
    (void)pipeline;
    (void)enable;
    (void)target_level;
    (void)max_gain;
    /* TODO: Implement AGC control */
    return 0;
}

int tas_ns_set_vad(struct tas_pipeline *pipeline, int enable, int probability)
{
    (void)pipeline;
    (void)enable;
    (void)probability;
    /* TODO: Implement VAD control */
    return 0;
}

int tas_ns_set_dereverb(struct tas_pipeline *pipeline, int enable, int level, int decay)
{
    (void)pipeline;
    (void)enable;
    (void)level;
    (void)decay;
    /* TODO: Implement dereverb control */
    return 0;
}
