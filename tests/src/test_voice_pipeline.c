// SPDX-License-Identifier: Apache-2.0
#include <zephyr/ztest.h>
#include <tas/pipeline.h>

ZTEST_SUITE(voice_pipeline, NULL, NULL, NULL, NULL, NULL);

ZTEST(voice_pipeline, test_independent_streams)
{
    struct tas_pipeline a, b;
    int16_t stereo[640] = {0};
    size_t na, nb;
    stereo[2*23] = stereo[2*23+1] = 8000;
    zassert_ok(tas_pipeline_init(&a, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    zassert_ok(tas_pipeline_init(&b, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    zassert_ok(tas_pipeline_add(&a, TAS_OP_REMIX, (int32_t[]){1}, 1));
    zassert_ok(tas_add_remix(&b, 1, NULL));
    zassert_equal(a.fmt.channels, 1);
    zassert_ok(tas_pipeline_alloc(&a));
    const uint8_t *pa = tas_pipeline_process_stream(&a, (uint8_t *)stereo, sizeof stereo, &na);
    const uint8_t *pb = tas_pipeline_process_stream(&b, (uint8_t *)stereo, sizeof stereo, &nb);
    zassert_not_null(pa);
    zassert_not_null(pb);
    zassert_true(pa != pb);
    zassert_equal(na, 640);
    zassert_equal(nb, na);
    zassert_mem_equal(pa, pb, na);
    zassert_true(((const int16_t *)pa)[23] > 7000);
    tas_pipeline_free(&b);
    for (int i = 0; i < 500; ++i) {
        zassert_equal_ptr(pa, tas_pipeline_process_stream(&a, (uint8_t *)stereo,
                                                        sizeof stereo, &na));
    }
    zassert_equal(a.perf_frame_count, 501);
    tas_pipeline_reset(&a);
    zassert_equal(a.fmt.channels, 2);
    tas_pipeline_free(&a);
}

ZTEST(voice_pipeline, test_chain)
{
    struct tas_pipeline p;
    int16_t in[640] = {0}, out[160];
    size_t n = sizeof out;
    struct tas_source_config cfg = {.sample_rate=16000, .channels=2, .frame_ms=20};
    zassert_ok(tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    zassert_ok(tas_add_stream_source(&p, &cfg));
    zassert_ok(tas_add_remix(&p, 1, NULL));
    zassert_ok(tas_add_highpass(&p, 100));
    zassert_ok(tas_add_resample(&p, 8000));
    for (int i = 0; i < 100; ++i) {
        zassert_ok(tas_pipeline_process_frame(&p, (uint8_t *)in, sizeof in,
                                             (uint8_t *)out, &n));
        zassert_equal(n, sizeof out);
    }
    tas_pipeline_free(&p);
}

ZTEST(voice_pipeline, test_ring_backpressure)
{
    static int16_t storage[1280], mono[320];
    struct ring_buf ring;
    struct tas_pipeline p;
    ring_buf_init(&ring, sizeof storage, (uint8_t *)storage);
    zassert_ok(tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0));
    zassert_ok(tas_add_remix(&p, 1, NULL));
    zassert_ok(tas_add_highpass(&p, 100));
    zassert_ok(tas_add_agc(&p, 6000, 200, 4096));
    zassert_ok(tas_add_limiter(&p));
    zassert_ok(tas_pipeline_set_buffers(&p, mono, sizeof mono, NULL, 0));
    zassert_ok(tas_pipeline_alloc(&p));
    const uint8_t *out;
    size_t n;
    for (int i = 0; i < 20; ++i) {
        uint8_t *dst;
        zassert_equal(ring_buf_put_claim(&ring, &dst, 1280), 1280);
        memset(dst, 0, 1280);
        ((int16_t *)dst)[20] = ((int16_t *)dst)[21] = 6000;
        zassert_ok(ring_buf_put_finish(&ring, 1280));
        zassert_ok(tas_pipeline_process_ring(&p, &ring, &out, &n));
        zassert_equal_ptr(out, mono);
        zassert_equal(n, sizeof mono);
        zassert_true(mono[10] > 5000);
    }
    zassert_equal(ring_buf_put(&ring, (const uint8_t *)mono, 80), 80);
    zassert_equal(tas_pipeline_process_ring(&p, &ring, &out, &n), -EAGAIN);
    zassert_equal(ring_buf_size_get(&ring), 80);
    tas_pipeline_free(&p);
}
