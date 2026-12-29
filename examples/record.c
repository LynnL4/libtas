// SPDX-License-Identifier: Apache-2.0
/* Raw PCM16, native endian: stereo stdin -> mono stdout. */
#include <tas/pipeline.h>
#include <stdio.h>
#include <string.h>

static int record(struct tas_pipeline *p, bool denoise, bool align)
{
    int16_t frame[640], workspace[320];
    struct tas_remix_config mix = {.max_lag = align ? 2 : 0};
    if (tas_add_remix(p, 1, &mix) || tas_add_highpass(p, 100)) return 1;
    if (denoise) {
#ifdef CONFIG_LIBTAS_NS
        if (tas_add_ns(p, 1, -12)) return 1;
#else
        fputs("Rebuild with -DTAS_WITH_SPEEXDSP=ON to use --denoise\n", stderr);
        return 1;
#endif
    }
    if (tas_add_agc(p, 6000, 200, 4096) || tas_add_limiter(p) ||
        tas_pipeline_set_buffers(p, workspace, sizeof workspace, NULL, 0) ||
        tas_pipeline_alloc(p)) return 1;

    size_t bytes;
    while ((bytes = fread(frame, 1, sizeof frame, stdin)) != 0) {
        if (bytes % (2 * sizeof(int16_t))) {
            fputs("Incomplete stereo sample pair\n", stderr);
            return 1;
        }
        memset((unsigned char *)frame + bytes, 0, sizeof frame - bytes);
        size_t n;
        const uint8_t *out = tas_pipeline_process_stream(p, (uint8_t *)frame,
                                                         sizeof frame, &n);
        if (!out || n != sizeof frame / 2 || fwrite(out, 1, bytes/2, stdout) != bytes/2)
            return 1;
    }
    return ferror(stdin) || fflush(stdout) != 0;
}

int main(int argc, char **argv)
{
    bool denoise = false, align = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--denoise")) denoise = true;
        else if (!strcmp(argv[i], "--align")) align = true;
        else {
            fputs("Usage: tas-record [--align] [--denoise] < stereo.pcm > mono.pcm\n", stderr);
            return 2;
        }
    }
    struct tas_pipeline p;
    if (tas_pipeline_init(&p, TAS_FMT_PCM16, 16000, 2, NULL, 0)) return 1;
    int rc = record(&p, denoise, align);
    tas_pipeline_free(&p);
    return rc;
}
