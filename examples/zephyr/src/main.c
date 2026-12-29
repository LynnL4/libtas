// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <zephyr/kernel.h>

enum { RATE = 16000, MS = 20, N = RATE * MS / 1000 };
static struct tas_highpass hp;
static struct tas_agc agc;
static struct tas_vad vad;
static int16_t frame[2 * N];

int main(void)
{
    if (tas_highpass_init(&hp, RATE, 100) || tas_agc_init(&agc, 6000, 200, 4096))
        return 1;

    /* Simulate one stereo frame, compact in place and detect before applying gain. */
    frame[2 * 16] = frame[2 * 16 + 1] = 8000;
    if (tas_remix(frame, frame, N, 2, 1, NULL)) return 1;
    tas_highpass_process(&hp, frame, frame, N, 1);
    if (tas_vad_process(&vad, frame, N, MS, 300, 200)) return 1;
    tas_agc_process(&agc, frame, frame, N, 1, MS);
    tas_limiter_process(frame, frame, N);
    printk("active=%d state=%zu bytes buffer=%zu bytes peak=%u\n",
           vad.active, sizeof hp + sizeof agc + sizeof vad, sizeof frame, vad.peak);
    return !vad.active;
}
