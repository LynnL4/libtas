// SPDX-License-Identifier: Apache-2.0
/* One SpeexDSP state per operation, even for stereo input. */
#include <tas/pipeline.h>
#include <tas/formats.h>
#include "../port.h"
#include <errno.h>
#include <speex/speex_preprocess.h>
#include <string.h>

struct ns_state {
    SpeexPreprocessState *ns;
    int voice;
};

static int process(struct tas_base_op *op, const uint8_t *input, size_t n,
                   uint8_t *output, size_t *size)
{
    if (n != op->data_size || *size < n) return -EINVAL;
    struct ns_state *s = op->state;
    int16_t *mono = (int16_t *)output;
    if (input != output) memcpy(output, input, n);
    if (op->fmt.channels == 2) {
        for (size_t i = 0; i < op->frame_size; ++i)
            mono[i] = ((int32_t)mono[2*i] + mono[2*i+1]) / 2;
    }
    s->voice = speex_preprocess_run(s->ns, mono);
    /* Preserve the legacy stereo contract without a fixed-size stack copy. */
    if (op->fmt.channels == 2) {
        for (size_t i = op->frame_size; i-- > 0;) {
            int16_t x = mono[i];
            mono[2*i] = mono[2*i+1] = x;
        }
    }
    *size = n;
    return 0;
}

static void cleanup(struct tas_base_op *op)
{
    struct ns_state *s = op->state;
    speex_preprocess_state_destroy(s->ns);
}

int tas_add_ns(struct tas_pipeline *p, int quality, int attenuation)
{
    if (!p || p->fmt.fourcc != TAS_FMT_PCM16 || !tas_format_validate(&p->fmt) ||
        quality < 0 || quality > 15 || attenuation < -100 || attenuation > 100)
        return -EINVAL;
    struct tas_base_op *op = tas_calloc(1, sizeof(*op));
    if (!op) return -ENOMEM;
    struct ns_state *s = tas_calloc(1, sizeof(*s));
    if (!s) {
        tas_free(op);
        return -ENOMEM;
    }
    op->frame_size = p->fmt.sample_rate * p->fmt.frame_ms / 1000;
    s->ns = speex_preprocess_state_init(op->frame_size, p->fmt.sample_rate);
    if (!s->ns) {
        tas_free(s);
        tas_free(op);
        return -ENOMEM;
    }
    int enabled = quality > 0;
    if (attenuation > 0) attenuation = -attenuation;
    speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, &attenuation);
    speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_DENOISE, &enabled);
    op->data_size = tas_format_frame_size(&p->fmt);
    op->fmt = p->fmt;
    op->type = TAS_OP_NS;
    op->state = s;
    op->process = process;
    op->cleanup = cleanup;
    op->in_place = true;
    tas_append(p, op);
    return 0;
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
        if (speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_AGC_TARGET, &target) ||
            speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_AGC_MAX_GAIN, &max_db))
            return -ENOTSUP;
    }
    return speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_AGC, &enable) ? -ENOTSUP : 0;
}

int tas_ns_set_vad(struct tas_pipeline *p, int enable, int probability)
{
    struct tas_base_op *op = find_ns(p);
    if (!op || probability < 0 || probability > 100) return -EINVAL;
    struct ns_state *s = op->state;
    if (speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_PROB_START, &probability))
        return -ENOTSUP;
    return speex_preprocess_ctl(s->ns, SPEEX_PREPROCESS_SET_VAD, &enable);
}

int tas_ns_set_dereverb(struct tas_pipeline *p, int enable, int level, int decay)
{
    (void)level;
    (void)decay;
    if (!find_ns(p)) return -EINVAL;
    /* SpeexDSP 1.2.1 ignores level and decay. Do not report a false success. */
    return enable ? -ENOTSUP : 0;
}
