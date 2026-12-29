// SPDX-License-Identifier: Apache-2.0
/* Read whole 20 ms stereo PCM16 frames and write mono Ogg Opus. */
#include <tas/pipeline.h>
#include <stdio.h>

static int encode(struct tas_pipeline *p)
{
    int16_t pcm[640];
    if (tas_add_remix(p, 1, NULL) || tas_add_highpass(p, 100)) return 1;
#ifdef CONFIG_LIBTAS_NS
    if (tas_add_ns(p, 1, -12)) return 1;
#endif
    if (tas_add_agc(p, 6000, 200, 4096) || tas_add_limiter(p) ||
        tas_add_opus_enc(p, 32000) || tas_add_ogg_mux(p) || tas_pipeline_alloc(p))
        return 1;
    size_t n;
    while ((n = fread(pcm, 1, sizeof pcm, stdin)) != 0) {
        if (n != sizeof pcm) {
            fputs("Expected whole 20 ms stereo frames\n", stderr);
            return 1;
        }
        const uint8_t *pages = tas_pipeline_process_stream(p, (uint8_t *)pcm, n, &n);
        if (!pages || fwrite(pages, 1, n, stdout) != n) return 1;
    }
    if (ferror(stdin) || !p->perf_frame_count) return 1;
    uint8_t last[1400];
    n = sizeof last;
    return tas_ogg_finalize(p, last, &n) || fwrite(last, 1, n, stdout) != n ||
           fflush(stdout) != 0;
}

int main(void)
{
    struct tas_pipeline p;
    if (tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0)) return 1;
    int rc = encode(&p);
    tas_pipeline_free(&p);
    return rc;
}
