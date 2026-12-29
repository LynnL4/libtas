// SPDX-License-Identifier: Apache-2.0
#include <tas/pipeline.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%d: %s\n", __LINE__, #x); exit(1); } } while (0)
static _Alignas(struct tas_base_op) uint8_t arena[16384];

static void routing(void)
{
    int16_t buf[8] = {1000, -200, INT16_MIN, INT16_MAX};
    CHECK(!tas_remix(buf, buf, 4, 1, 2, NULL));
    CHECK(buf[0] == 1000 && buf[1] == 1000 && buf[5] == INT16_MIN && buf[7] == INT16_MAX);
    CHECK(!tas_remix(buf, buf, 4, 2, 1, NULL));
    CHECK(buf[1] == -200 && buf[2] == INT16_MIN);
    int16_t swap[] = {0, TAS_MIX_ONE, TAS_MIX_ONE, 0};
    CHECK(!tas_remix(buf, buf, 2, 2, 2, swap));
    CHECK(buf[0] == -200 && buf[1] == 1000 && buf[2] == INT16_MAX && buf[3] == INT16_MIN);
    int16_t weighted[] = {12288, 4096};
    CHECK(!tas_remix(buf, buf, 2, 2, 1, weighted));
    CHECK(buf[0] == 100 && buf[1] == 16383);
    int16_t hot[] = {INT16_MIN, INT16_MIN};
    buf[0] = buf[1] = INT16_MIN;
    CHECK(!tas_remix(buf, buf, 1, 2, 1, hot));
    CHECK(buf[0] == INT16_MAX);
    CHECK(tas_remix(buf, buf, 1, 2, 3, NULL) == -EINVAL);
}

static void activity(void)
{
    struct tas_pipeline p;
    struct tas_vad v;
    struct tas_format fmt = {TAS_FMT_PCM16, 8000, 1, 10, 0};
    CHECK(!tas_pipeline_init_format(&p, &fmt));
    CHECK(tas_vad_get(&p, &v) == -ENOENT);
    CHECK(!tas_pipeline_set_arena(&p, arena, sizeof arena));
    CHECK(!tas_add_vad(&p, 300, 20));
    CHECK(!tas_add_volume(&p, 256));
    CHECK(!tas_add_remix(&p, 2, NULL));
    int16_t in[80];
    for (int i = 0; i < 80; ++i) in[i] = -1000;
    size_t n;
    const int16_t *out = (const int16_t *)tas_pipeline_process_stream(&p, (uint8_t *)in, sizeof in, &n);
    CHECK(out && n == 320 && out[159] == -1000);
    CHECK(!tas_vad_get(&p, &v) && v.active && v.peak == 1000 && v.mean_square == 1000000);
    CHECK(tas_volume_set(&p, -1) == -EINVAL);
    CHECK(!tas_volume_set(&p, 0));
    out = (const int16_t *)tas_pipeline_process_stream(&p, (uint8_t *)in, sizeof in, &n);
    CHECK(out && out[0] < -950 && out[159] == 0);
    for (int i = 1; i < 160; ++i) CHECK(out[i] >= out[i-1]);
    memset(in, 0, sizeof in);
    for (int i = 0; i < 3; ++i) {
        CHECK(tas_pipeline_process_stream(&p, (uint8_t *)in, sizeof in, &n));
        CHECK(!tas_vad_get(&p, &v) && v.active == (i < 2) && !v.peak);
    }
    tas_pipeline_free(&p);
}

static void storage(void)
{
    struct tas_pipeline p;
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    CHECK(!tas_pipeline_set_arena(&p, arena, 1));
    CHECK(tas_add_limiter(&p) == -ENOSPC && !p.first_op && !p.arena_used);
    CHECK(!tas_pipeline_set_arena(&p, arena, 256));
    CHECK(tas_pipeline_set_buffers(&p, arena, 128, NULL, 0) == -EINVAL);
    CHECK(tas_pipeline_add(&p, TAS_OP_SOURCE, NULL, 0) == -ENOTSUP);
    CHECK(!tas_add_remix(&p, 1, NULL));
    size_t mark = p.arena_used;
    CHECK(tas_pipeline_alloc(&p) == -ENOSPC && p.arena_used == mark);
    tas_pipeline_reset(&p);
    CHECK(!p.arena_used && p.arena == arena && p.fmt.channels == 2);
    CHECK(!tas_pipeline_set_arena(&p, arena, sizeof arena));
    int16_t left[] = {TAS_MIX_ONE, 0};
    struct tas_remix_config cfg = {.matrix_q14 = left, .matrix_len = 2, .max_lag = 2};
    CHECK(tas_add_remix(&p, 2, &cfg) == -EINVAL);
    CHECK(!tas_add_remix(&p, 1, &cfg));
    left[0] = 0;
    CHECK(!tas_add_resample(&p, 8000));
    CHECK(!tas_pipeline_alloc(&p));
    CHECK(p.capacity[0] == 640 && p.capacity[1] == 320);
    CHECK(tas_add_agc(&p, 6000, 200, 4096) == -EBUSY);
    int16_t in[640] = {8000, -9000};
    size_t n;
    const uint8_t *out = tas_pipeline_process_stream(&p, (uint8_t *)in, sizeof in, &n);
    CHECK(out && n == 320 && ((const int16_t *)out)[0] == 8000);
    CHECK(out == p.scratch[1] && p.scratch[0] >= arena && out + n <= arena + sizeof arena);
    tas_pipeline_free(&p);
    CHECK(!p.arena && !p.arena_used);
}

static void formats(void)
{
    struct tas_pipeline p;
    const int rates[] = {8000, 12000, 16000, 22050, 24000, 32000, 44100, 48000};
    int16_t in[5760];
    for (unsigned i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        for (int ms = 10; ms <= 60; ms += 10) {
            struct tas_format fmt = {TAS_FMT_PCM16, rates[i], 2, ms, 0};
            int rc = tas_pipeline_init_format(&p, &fmt);
            if (rates[i] * ms % 1000) {
                CHECK(rc == -EINVAL);
                continue;
            }
            CHECK(!rc && !tas_pipeline_set_arena(&p, arena, sizeof arena));
            CHECK(!tas_add_highpass(&p, 80) && !tas_add_vad(&p, 100, 200));
            CHECK(!tas_add_agc(&p, 6000, 200, 4096));
            CHECK(!tas_add_volume(&p, 512) && !tas_add_limiter(&p));
            CHECK(!tas_pipeline_alloc(&p));
            int frames = rates[i] * ms / 1000;
            for (int j = 0; j < frames; ++j) {
                in[2*j] = j % 2 ? INT16_MAX : INT16_MIN;
                in[2*j+1] = 0;
            }
            size_t n;
            const int16_t *out = (const int16_t *)tas_pipeline_process_stream(&p, (uint8_t *)in,
                                                                              frames*4, &n);
            CHECK(out && n == (size_t)frames*4);
            for (int j = 0; j < frames; ++j)
                CHECK(out[2*j+1] == 0 && abs(out[2*j]) <= 31000);
            struct tas_vad level;
            CHECK(!tas_vad_get(&p, &level) && level.peak == 32768 && level.active);
            tas_pipeline_free(&p);
        }
    }
}

static void multichannel(void)
{
    struct tas_pipeline p;
    int16_t buf[32*32], ref[32*32];
    /* Exercise every expansion, compression and equal-size permutation. */
    for (int a = 1; a <= 32; ++a) {
        for (int b = 1; b <= 32; ++b) {
            int16_t matrix[32*32] = {0};
            for (int i = 0; i < b; ++i) matrix[i*a + (i+1)%a] = TAS_MIX_ONE;
            for (int i = 0; i < 32*a; ++i) buf[i] = i - 50;
            CHECK(!tas_remix(buf, ref, 32, a, b, matrix));
            CHECK(!tas_remix(buf, buf, 32, a, b, matrix));
            for (int i = 0; i < 32*b; ++i) {
                CHECK(buf[i] == ref[i]);
                CHECK(buf[i] == (i/b)*a + (i%b+1)%a - 50);
            }
        }
    }
    CHECK(tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 33, NULL, 0) == -EINVAL);
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 11025, 6, NULL, 0));
    CHECK(p.fmt.frame_samples == 221);
    tas_pipeline_free(&p);

    struct tas_format fmt = {.fourcc=TAS_FMT_PCM16, .sample_rate=44100,
                             .channels=4, .frame_samples=256};
    CHECK(!tas_pipeline_init_format(&p, &fmt));
    CHECK(!tas_pipeline_set_arena(&p, arena, sizeof arena));
    CHECK(tas_add_remix(&p, 2, NULL) == -EINVAL);
    int16_t pair[] = {8192, 0, 8192, 0, 0, 8192, 0, 8192};
    struct tas_remix_config cfg = {.matrix_q14=pair, .matrix_len=7};
    CHECK(tas_add_remix(&p, 2, &cfg) == -EINVAL);
    cfg.matrix_len++;
    CHECK(!tas_add_resample(&p, 16000));
    CHECK(!tas_add_remix(&p, 2, &cfg));
    CHECK(!tas_add_vad(&p, 100, 20));
    CHECK(!tas_add_volume(&p, 256));
    CHECK(!tas_add_limiter(&p));
    CHECK(!tas_pipeline_alloc(&p));
    for (int i = 0; i < 256; ++i) {
        buf[4*i] = 1000;
        buf[4*i+1] = -2000;
        buf[4*i+2] = 3000;
        buf[4*i+3] = -4000;
    }
    size_t total = 0;
    for (int block = 0; block < 441; ++block) {
        size_t n;
        const int16_t *out = (const int16_t *)tas_pipeline_process_stream(
            &p, (uint8_t *)buf, sizeof buf, &n);
        CHECK(out && (n == 92*4 || n == 93*4));
        for (size_t i = 0; i < n/4; ++i)
            CHECK(out[2*i] == 2000 && out[2*i+1] == -3000);
        total += n/4;
    }
    CHECK(total == 40960);
    tas_pipeline_free(&p);
}

static void wide_format(void)
{
    struct tas_pipeline p;
    struct tas_format fmt = {TAS_FMT_PCM16, 192000, 32, 1, 0};
    CHECK(!tas_pipeline_init_format(&p, &fmt));
    CHECK(!tas_pipeline_set_arena(&p, arena, sizeof arena));
    CHECK(!tas_add_highpass(&p, 100));
    CHECK(!tas_add_agc(&p, 6000, 200, 4096));
    CHECK(!tas_add_remix(&p, 1, NULL));
    CHECK(!tas_pipeline_alloc(&p));
    int16_t in[32*192] = {0};
    in[31] = INT16_MIN;
    size_t n;
    const int16_t *out = (const int16_t *)tas_pipeline_process_stream(
        &p, (uint8_t *)in, sizeof in, &n);
    CHECK(out && n == 384 && out[0] < -900);
    tas_pipeline_free(&p);
}

static void representations(void)
{
    struct tas_pipeline p;
    const uint8_t raw[] = {0, 0, 128, 0, 0, 0, 255, 255, 127, 0, 0, 192};
    struct tas_format fmt = {TAS_FMT_S24LE, 96000, 4, 0, 1};
    CHECK(!tas_pipeline_init_format(&p, &fmt));
    CHECK(!tas_pipeline_set_arena(&p, arena, sizeof arena));
    CHECK(tas_add_remix(&p, 1, NULL) == -EINVAL);
    CHECK(!tas_add_convert(&p, TAS_FMT_PCM16));
    CHECK(!tas_add_convert(&p, TAS_FMT_S32LE));
    CHECK(!tas_add_convert(&p, TAS_FMT_U8));
    CHECK(!tas_add_convert(&p, TAS_FMT_PCM16));
    size_t n;
    const int16_t *pcm = (const int16_t *)tas_pipeline_process_stream(&p, raw, sizeof raw, &n);
    CHECK(pcm && n == 8 && pcm[0] == INT16_MIN && pcm[1] == 0);
    CHECK(pcm[2] == 32512 && pcm[3] == -16384);
    tas_pipeline_reset(&p);
    CHECK(!tas_add_convert(&p, TAS_FMT_S32LE));
    CHECK(!tas_add_convert(&p, TAS_FMT_S24LE));
    const uint8_t *packed = tas_pipeline_process_stream(&p, raw, sizeof raw, &n);
    CHECK(packed && n == sizeof raw && !memcmp(packed, raw, n));
    tas_pipeline_free(&p);
}

int main(void)
{
    routing();
    representations();
    multichannel();
    wide_format();
    activity();
    storage();
    formats();
    return 0;
}
