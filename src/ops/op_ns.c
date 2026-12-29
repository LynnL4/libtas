// SPDX-License-Identifier: Apache-2.0
/* Independent channel histories. One shared deinterleaving buffer. */
#include <tas/pipeline.h>
#include <tas/formats.h>
#include "../port.h"
#include <errno.h>
#include <speex/speex_preprocess.h>
#include <string.h>

struct ns_state {
    int16_t *mono;
    unsigned channels;
    SpeexPreprocessState *ns[];
};

static int control(struct ns_state *s, int request, int *value)
{
    for (unsigned c = 0; c < s->channels; ++c)
        if (speex_preprocess_ctl(s->ns[c], request, value)) return -ENOTSUP;
    return 0;
}

static int process(struct tas_base_op *op, const uint8_t *input, size_t n,
                   uint8_t *output, size_t *size)
{
    if (n != op->data_size || *size < n) return -EINVAL;
    struct ns_state *s = op->state;
    int16_t *pcm = (int16_t *)output;
    if (input != output) memcpy(output, input, n);
    if (s->channels == 1) {
        speex_preprocess_run(s->ns[0], pcm);
    } else {
        for (unsigned c = 0; c < s->channels; ++c) {
            for (size_t i = 0; i < op->frame_size; ++i)
                s->mono[i] = pcm[i*s->channels+c];
            speex_preprocess_run(s->ns[c], s->mono);
            for (size_t i = 0; i < op->frame_size; ++i)
                pcm[i*s->channels+c] = s->mono[i];
        }
    }
    *size = n;
    return 0;
}

static void cleanup(struct tas_base_op *op)
{
    struct ns_state *s = op->state;
    for (unsigned c = 0; c < s->channels; ++c)
        if (s->ns[c]) speex_preprocess_state_destroy(s->ns[c]);
    tas_free(s->mono);
}

int tas_add_ns(struct tas_pipeline *p, int quality, int attenuation)
{
    if (p && p->arena) return -ENOTSUP;
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || !tas_format_validate(&p->fmt) ||
        quality < 0 || quality > 15 || attenuation < -100 || attenuation > 100)
        return -EINVAL;
    size_t samples = tas_format_frame_samples(&p->fmt);
    unsigned channels = p->fmt.channels;
    if (p->fmt.sample_rate > 48000 || samples * 1000 < p->fmt.sample_rate * 10 ||
        samples * 1000 > p->fmt.sample_rate * 60 ||
        (p->last_op && p->last_op->variable_frames)) return -ENOTSUP;
    struct tas_base_op *op = tas_calloc(1, sizeof(*op));
    if (!op) return -ENOMEM;
    struct ns_state *s = tas_calloc(1, sizeof(*s) + channels * sizeof(*s->ns));
    if (!s) {
        tas_free(op);
        return -ENOMEM;
    }
    int rc = -ENOMEM;
    op->frame_size = samples;
    op->state = s;
    s->channels = channels;
    if (channels > 1) {
        s->mono = tas_malloc(samples * sizeof(int16_t));
        if (!s->mono) goto fail;
    }
    for (unsigned c = 0; c < channels; ++c) {
        s->ns[c] = speex_preprocess_state_init(samples, p->fmt.sample_rate);
        if (!s->ns[c]) goto fail;
    }
    int enabled = quality > 0;
    if (attenuation > 0) attenuation = -attenuation;
    if (control(s, SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, &attenuation) ||
        control(s, SPEEX_PREPROCESS_SET_DENOISE, &enabled)) {
        rc = -ENOTSUP;
        goto fail;
    }
    op->data_size = tas_format_frame_size(&p->fmt);
    op->fmt = p->fmt;
    op->type = TAS_OP_NS;
    op->process = process;
    op->cleanup = cleanup;
    op->in_place = true;
    tas_append(p, op);
    return 0;
fail:
    cleanup(op);
    tas_free(s);
    tas_free(op);
    return rc;
}

static struct tas_base_op *find_ns(struct tas_pipeline *p)
{
    for (struct tas_base_op *op = p ? p->first_op : NULL; op; op = op->next)
        if (op->type == TAS_OP_NS) return op;
    return NULL;
}

/* 10^(-1/20) rounded to Q15. Only used at setup, not in the audio loop. */
static int attenuate(int value, int db)
{
    while (db-- > 0) value = (value * 29205 + 16384) / 32768;
    return value;
}

int tas_ns_set_agc(struct tas_pipeline *p, int enable, int target_db, int max_db)
{
    struct tas_base_op *op = find_ns(p);
    if (!op) return -EINVAL;
    struct ns_state *s = op->state;
    /* Legacy API controls only the optional backend's own AGC. */
    if (enable) {
        if (target_db < 1 || target_db > 60 || max_db < 0 || max_db > 24)
            return -EINVAL;
        int target = attenuate(INT16_MAX, target_db);
        if (control(s, SPEEX_PREPROCESS_SET_AGC_TARGET, &target) ||
            control(s, SPEEX_PREPROCESS_SET_AGC_MAX_GAIN, &max_db))
            return -ENOTSUP;
    }
    return control(s, SPEEX_PREPROCESS_SET_AGC, &enable) ? -ENOTSUP : 0;
}

int tas_ns_set_vad(struct tas_pipeline *p, int enable, int probability)
{
    struct tas_base_op *op = find_ns(p);
    if (!op || probability < 0 || probability > 100) return -EINVAL;
    struct ns_state *s = op->state;
    if (control(s, SPEEX_PREPROCESS_SET_PROB_START, &probability))
        return -ENOTSUP;
    return control(s, SPEEX_PREPROCESS_SET_VAD, &enable);
}

int tas_ns_set_dereverb(struct tas_pipeline *p, int enable, int level, int decay)
{
    (void)level;
    (void)decay;
    if (!find_ns(p)) return -EINVAL;
    /* SpeexDSP 1.2.1 ignores level and decay. Do not report a false success. */
    return enable ? -ENOTSUP : 0;
}
