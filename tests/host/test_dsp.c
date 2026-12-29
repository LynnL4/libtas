// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <tas/pipeline.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)
enum { N = TAS_DSP_SAMPLES };

static void boundaries(void)
{
    struct tas_pipeline p;
    int16_t in[N] = {0}, out[N] = {123};
    size_t n = sizeof out;
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 1, NULL, 0));
    CHECK(tas_add_mic_merge(&p, true) == -EINVAL);
    CHECK(tas_add_agc(&p, 200, 200, 256) == -EINVAL);
    CHECK(tas_add_agc(&p, 6000, 0, 4097) == -EINVAL);
    CHECK(!p.first_op);
    int32_t params[] = {6000, 200, 4096};
    CHECK(!tas_pipeline_add(&p, TAS_OP_AGC, params, 3));
    CHECK(p.first_op == p.last_op && p.first_op->type == TAS_OP_AGC);
    CHECK(tas_pipeline_process_frame(&p, (uint8_t *)in, sizeof in-2,
                                     (uint8_t *)out, &n) == -EINVAL);
    n -= 2;
    CHECK(tas_pipeline_process_frame(&p, (uint8_t *)in, sizeof in,
                                     (uint8_t *)out, &n) == -ENOSPC);
    CHECK(out[0] == 123);
    tas_pipeline_free(&p);
}

static void alignment(void)
{
    for (int d = -1; d <= 1; d++) {
        int16_t in[2*N] = {0};
        in[2*31] = INT16_MIN;
        in[2*(31+d)+1] = INT16_MIN;
        CHECK(tas_mic_merge(in, in, true) == d && in[31] == INT16_MIN);
        for (int i = 0; i < N; ++i) CHECK(i == 31 || !in[i]);
    }
    int16_t in[2*N];
    for (int i = 0; i < N; ++i) in[2*i] = in[2*i+1] = i%2 ? INT16_MAX : INT16_MIN;
    CHECK(tas_mic_merge(in, in, true) == 0);
    CHECK(in[0] == INT16_MIN && in[1] == INT16_MAX);
    memset(in, 0, sizeof in);
    in[20] = in[23] = 900;
    CHECK(!tas_mic_merge(in, in, false));
    CHECK(in[10] == 450 && in[11] == 450);
}

static void stages(void)
{
    struct tas_highpass hp = {0};
    int16_t in[N] = {INT16_MAX, INT16_MIN, -26000, 26000}, out[N];
    tas_limiter_process(in, out);
    CHECK(out[0] > 26000 && out[0] <= 31000 && out[1] < -26000);
    CHECK(out[2] == -26000 && out[3] == 26000);
    for (int i = 0; i < N; ++i) in[i] = 12000;
    tas_highpass_process(&hp, in, out);
    CHECK(out[0] == 12000 && abs(out[N-1]) <= 1);
    for (int i = 0; i < N; ++i) in[i] = INT16_MIN;
    tas_highpass_process(&hp, in, out);
    CHECK(out[0] == INT16_MIN);
}

static void dynamics(void)
{
    struct tas_agc s, independent;
    int16_t in[N], out[N];
    CHECK(!tas_agc_init(&s, 6000, 200, 4096));
    CHECK(!tas_agc_init(&independent, 6000, 200, 4096));
    for (int i = 0; i < N; ++i) in[i] = 50;
    for (int i = 0; i < 30; ++i) tas_agc_process(&s, in, out);
    CHECK(out[N-1] == 50);
    for (int i = 0; i < N; ++i) in[i] = 300;
    for (int i = 0; i < 1500; ++i) tas_agc_process(&s, in, out);
    CHECK(out[N-1] > 4500 && out[N-1] <= 4800);
    CHECK(independent.gain_q16 == 65536);
    for (int i = 0; i < N; ++i) in[i] = i%2 ? INT16_MAX : INT16_MIN;
    tas_agc_process(&s, in, out);
    for (int i = 0; i < N; ++i) CHECK(i%2 ? out[i] > 0 : out[i] < 0);
    for (int i = 0; i < 40; ++i) tas_agc_process(&s, in, out);
    CHECK(abs(out[N-1]) < 9000);
    CHECK(!tas_agc_init(&s, 6000, 200, 4096));
    CHECK(s.envelope == 0 && s.gain_q16 == independent.gain_q16);
}

/* Compare caller-owned, in-place kernels with independent pipeline nodes. */
static void stress(void)
{
    struct tas_pipeline p;
    struct tas_highpass hp = {0};
    struct tas_agc agc;
    uint32_t x = 91;
    int16_t in[2*N], buf[2*N], out[N];
    CHECK(!tas_agc_init(&agc, 6000, 200, 4096));
    CHECK(!tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    CHECK(!tas_add_mic_merge(&p, true));
    CHECK(!tas_add_highpass(&p));
    CHECK(!tas_add_agc(&p, 6000, 200, 4096));
    CHECK(!tas_add_limiter(&p));
    CHECK(!p.last_op->state);
    CHECK(!tas_pipeline_set_buffers(&p, out, sizeof out, NULL, 0));
    CHECK(!tas_pipeline_alloc(&p));
    for (int frame = 0; frame < 3000; ++frame) {
        for (int i = 0; i < 2*N; ++i) {
            x = 1664525u*x + 1013904223u;
            in[i] = (int16_t)((int32_t)(x >> 16) - 32768);
        }
        memcpy(buf, in, sizeof in);
        tas_mic_merge(buf, buf, true);
        tas_highpass_process(&hp, buf, buf);
        tas_agc_process(&agc, buf, buf);
        tas_limiter_process(buf, buf);
        size_t n;
        CHECK(tas_pipeline_process_stream(&p, (uint8_t *)in, sizeof in, &n) == (uint8_t *)out);
        CHECK(n == sizeof out && !memcmp(out, buf, n));
        for (int i = 0; i < N; ++i) CHECK(abs(out[i]) <= 31000);
    }
    tas_pipeline_free(&p);
}

int main(void)
{
    boundaries();
    alignment();
    stages();
    dynamics();
    stress();
    return 0;
}
