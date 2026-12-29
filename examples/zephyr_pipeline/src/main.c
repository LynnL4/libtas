// SPDX-License-Identifier: Apache-2.0
#include <tas/pipeline.h>
#include <zephyr/kernel.h>

static struct tas_pipeline pipeline;
static _Alignas(struct tas_base_op) uint8_t storage[1152];
static int16_t input[640];

int main(void)
{
    struct tas_pipeline *p = &pipeline;
    struct tas_format fmt = {TAS_FMT_PCM16, 16000, 2, 20, 0};
    if (tas_pipeline_init_format(p, &fmt) ||
        tas_pipeline_set_arena(p, storage, sizeof storage) ||
        tas_add_remix(p, 1, NULL) || tas_add_highpass(p, 100) ||
        tas_add_vad(p, 300, 200) || tas_add_agc(p, 6000, 200, 4096) ||
        tas_add_limiter(p) || tas_pipeline_alloc(p)) return 1;

    input[32] = input[33] = 8000;
    size_t n;
    struct tas_vad level;
    const uint8_t *out = tas_pipeline_process_stream(p, (uint8_t *)input, sizeof input, &n);
    if (!out || n != 640 || tas_vad_get(p, &level) || !level.active) return 1;
    printk("PCM pipeline OK, arena used=%zu/%zu, input=%zu, pipeline=%zu, peak=%u\n",
           p->arena_used, sizeof storage, sizeof input, sizeof pipeline, level.peak);
    tas_pipeline_free(p);
    return 0;
}
