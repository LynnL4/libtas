// SPDX-License-Identifier: Apache-2.0
#include <tas/dsp.h>
#include <zephyr/kernel.h>

static struct tas_highpass hp;
static struct tas_agc agc;
static int16_t frame[TAS_DSP_SAMPLES * 2];

int main(void)
{
    if (tas_agc_init(&agc, 6000, 200, 4096)) return 1;
    /* Simulate an impulse arriving one sample later on the right. */
    frame[2 * 16] = 8000;
    frame[2 * 17 + 1] = 8000;
    int lag = tas_mic_merge(frame, frame, true);
    tas_highpass_process(&hp, frame, frame);
    tas_agc_process(&agc, frame, frame);
    tas_limiter_process(frame, frame);
    printk("lag=%d state=%zu bytes buffer=%zu bytes peak=%d\n",
           lag, sizeof hp + sizeof agc, sizeof frame, frame[16]);
    return lag != 1;
}
