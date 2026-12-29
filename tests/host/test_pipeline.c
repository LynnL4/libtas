// SPDX-License-Identifier: Apache-2.0
#include <tas/pipeline.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) {fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1);} } while (0)
static void recording(void)
{
    struct tas_pipeline p;
    int16_t in[640] = {0}, mono[320];
    in[22] = in[23] = 8000;
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    CHECK(tas_add_highpass(&p, 0) == -EINVAL);
    CHECK(!tas_add_remix(&p, 1, NULL));
    CHECK(!tas_add_highpass(&p, 100));
#ifdef CONFIG_LIBTAS_NS
    CHECK(!tas_add_ns(&p, 1, -12));
    int rc = tas_ns_set_agc(&p, 1, 14, 24);
    CHECK(!rc || rc == -ENOTSUP);
    if (!rc) CHECK(!tas_ns_set_agc(&p, 0, 0, 0));
#endif
    CHECK(!tas_add_agc(&p, 6000, 200, 4096));
    CHECK(!tas_add_limiter(&p));
    CHECK(!tas_pipeline_set_buffers(&p, mono, sizeof mono, NULL, 0));
    CHECK(!tas_pipeline_alloc(&p));
    for (int i = 0; i < 100; ++i) {
        size_t n;
        CHECK(tas_pipeline_process_stream(&p, (uint8_t *)in, sizeof in, &n) == (uint8_t *)mono);
        CHECK(n == sizeof mono);
#ifndef CONFIG_LIBTAS_NS
        if (!i) CHECK(mono[11] > 7000);
#endif
    }
    tas_pipeline_free(&p);
    CHECK(!tas_add_remix(&p, 1, NULL));
    CHECK(!tas_pipeline_set_buffers(&p, mono, sizeof mono-2, NULL, 0));
    CHECK(tas_pipeline_alloc(&p) == -ENOSPC);
    tas_pipeline_free(&p);
}

static void resample(void)
{
    struct tas_pipeline p;
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 8000, 2, NULL, 0));
    CHECK(!tas_add_resample(&p, 16000));
    int16_t in[320], out[640];
    for (int i = 0; i < 160; ++i) {
        in[2*i] = i*2;
        in[2*i+1] = -i*2;
    }
    size_t n = sizeof out;
    CHECK(!tas_pipeline_process_frame(&p, (uint8_t *)in, sizeof in, (uint8_t *)out, &n));
    CHECK(n == sizeof out && out[6] == 1 && out[7] == -1);
    CHECK(!tas_pipeline_process_frame(&p, (uint8_t *)in, sizeof in, (uint8_t *)out, &n));
    CHECK(n == sizeof out && out[0] == 318 && out[1] == -318);
    tas_pipeline_free(&p);
}

static void ogg(void)
{
    struct tas_pipeline p;
    CHECK(!tas_pipeline_init(&p, TAS_FMT_OPUS, 48000, 1, NULL, 0));
    CHECK(!tas_add_ogg_mux(&p));
    uint8_t packet[1275] = {0};
    size_t n;
    const uint8_t *page = tas_pipeline_process_stream(&p, packet, sizeof packet, &n);
    CHECK(page && n > sizeof packet && !memcmp(page + 28, "OpusHead", 8));
    page = tas_pipeline_process_stream(&p, packet, sizeof packet, &n);
    CHECK(n == 1275 + 27 + 6 && page[26] == 6 && page[32] == 0);
    tas_pipeline_free(&p);
}

#ifdef CONFIG_LIBTAS_NS
static void channel_isolation(void)
{
    struct tas_pipeline p;
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 4, NULL, 0));
    CHECK(!tas_add_ns(&p, 0, -12));
    int16_t in[1280] = {0};
    for (int i = 0; i < 320; ++i) in[4*i+2] = (i * 7919 % 16000) - 8000;
    bool signal = false;
    for (int block = 0; block < 6; ++block) {
        size_t n;
        const int16_t *out = (const int16_t *)tas_pipeline_process_stream(
            &p, (uint8_t *)in, sizeof in, &n);
        CHECK(out && n == sizeof in);
        for (int i = 0; i < 320; ++i) {
            if (abs(out[4*i+2]) > 100) signal = true;
            CHECK(abs(out[4*i]) < 10 && abs(out[4*i+1]) < 10 && abs(out[4*i+3]) < 10);
        }
    }
    CHECK(signal);
    tas_pipeline_free(&p);
}
#endif

int main(void)
{
#ifdef CONFIG_LIBTAS_NS
    channel_isolation();
#endif
    recording();
    resample();
    ogg();
    return 0;
}
