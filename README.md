# libtas · Tiny Audio Stream

[中文说明](README.zh-CN.md) · [Contributing](CONTRIBUTING.md) · [Changes](CHANGELOG.md)

libtas is a C11 streaming audio library for MCUs, Zephyr and hosts. An
application describes its input, chains individual operations and supplies one
block at a time. Each operation checks the incoming format and publishes the
next format. Built-in PCM operations can run entirely in caller-owned memory.

A few possible applications are a level-triggered recorder, a multichannel
capture adapter and a stereo voice recorder with optional Opus encoding.

## Four input channels to two outputs

This example combines channels 1 and 3 on the left and channels 2 and 4 on the
right. It changes the sample rate separately. A 3840-byte input block produces
640 bytes of interleaved stereo PCM16.

```c
#include <tas/pipeline.h>

static struct tas_pipeline stream;
static _Alignas(struct tas_base_op) uint8_t storage[4096];

int start(void)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16, .sample_rate = 48000,
        .channels = 4, .frame_samples = 480
    };
    const int16_t matrix[] = {
        8192,    0, 8192,    0,
           0, 8192,    0, 8192
    };
    struct tas_remix_config mix = {.matrix_q14 = matrix, .matrix_len = 8};
    int rc = tas_pipeline_init_format(&stream, &fmt);
    if (!rc) rc = tas_pipeline_set_arena(&stream, storage, sizeof storage);
    if (!rc) rc = tas_add_remix(&stream, 2, &mix);
    if (!rc) rc = tas_add_resample(&stream, 16000);
    if (!rc) rc = tas_pipeline_alloc(&stream);
    return rc;
}
```

After starting, call `tas_pipeline_process_stream(&stream, input, bytes, &written)`
per block. Read only the returned byte count. The output is borrowed until the
next process, reconfiguration, finalize, reset or free. Use
`tas_pipeline_process_frame` to copy into an application buffer. Its size
argument holds capacity on entry. Serialize access to each stream and call
`tas_pipeline_free` when finished.

See the [static pipeline](examples/zephyr_pipeline/src/main.c),
[direct kernels](examples/zephyr/src/main.c), [PCM CLI](examples/record.c)
and [Ogg Opus encoder](examples/encode.c) for complete examples.

## Formats and operations

The PCM pipeline handles **1–32 interleaved channels, 8–192 kHz and blocks
up to 120 ms**. Specify frame_samples per channel or frame_ms for an integral
number of samples. If both are provided they must agree. The convenience
initializer defaults to 20 ms rounded to the nearest whole sample. Pipeline
lengths are bytes. Align PCM16 input for int16_t.

| Operation | Behavior |
| --- | --- |
| convert | Unsigned U8, native signed PCM16, packed signed S24LE and S32LE. Narrowing discards low bits. |
| remix | N to M routing and mixing using a row-major Q14 matrix. Optional delay correction during stereo downmix. |
| resample | Linear interpolation with persistent phase and per-channel history. Apply a low-pass filter before downsampling if alias rejection matters. |
| highpass | First-order high-pass with configurable cutoff and independent channel states. |
| vad | RMS threshold and hangover. tas_vad_get returns activity, peak and mean square. Loud non-speech sounds can trigger it. |
| agc | Peak envelope with linked gain across channels, frame peak protection and a sample ramp. Target and gate use PCM units. |
| volume | Q8 gain, 256 for unity. tas_volume_set ramps to the new setting over one block. |
| limiter | Stateless soft knee at 26000. |
| ns | Optional SpeexDSP. Fixed blocks of 10–60 ms at up to 48 kHz. Each channel needs its own backend state. Downmix first to save memory when recording mono. |
| opus_enc / ogg_mux | Optional libopus encoder with built-in Ogg writer. Mono/stereo at 8, 12, 16, 24 or 48 kHz. Fixed blocks of 10, 20, 40 or 60 ms. Call tas_ogg_finalize to flush the encoder and end the stream. |

DSP nodes operate on PCM16. Use convert at the boundaries for other integer
formats. Resampling may yield variable block lengths. For 256 samples at
44.1 kHz, a 16 kHz output alternates between 92 and 93 samples per channel.
The format indicates capacity. Use the actual returned size and reframe
variable output in the application before a fixed-frame encoder.

### Mixing

Each matrix row defines one output, with one coefficient per input. Unity is
16384. Coefficients may be negative. The node copies the matrix. With NULL
options, equal layouts pass through, mono is duplicated and downmix to mono
averages the inputs. Specify the matrix for other mappings.

For correlated stereo microphones, pass `struct tas_remix_config mix = {.max_lag = 2};`
to `tas_add_remix(&stream, 1, &mix)`. A radius of 1–8 samples enables a
DC-corrected correlation search. Low-confidence blocks retain the previous
delay. A short history delays the earlier signal during the mix. No intermediate
stereo block is required. Leave max_lag at zero for ordinary program audio.

## Memory

Set an aligned arena before adding built-in PCM nodes. Storage covers node
state and up to two alternating work buffers. Exhaustion returns -ENOSPC.
After tas_pipeline_alloc, topology is fixed until tas_pipeline_reset rewinds
the arena. Read arena_used for the actual footprint. Without an arena, the
default build allocates nodes at setup. tas_pipeline_set_buffers optionally
supplies separate workspaces. External backends, Ogg and file operations
require the normal heap-enabled configuration.

In the nRF5340 application-core build of the static example, the ELF reserves
1152 bytes for the arena, 128 for the pipeline and 1280 for the input. The
640-byte mono scratch buffer is part of the arena. The direct-kernel example
uses a 1280-byte in-place buffer and 36 bytes of algorithm state. These are
symbol sizes excluding stack and system overhead. The implementation uses
scalar C. Hardware timing, Helium acceleration and listening quality remain
unverified.

## Build and test

Use CMake 3.21 or later and a C11 compiler. Python 3 enables the CLI tests.
The standalone MCU profile disables heap calls, logging, timers and external
backends. Supply a toolchain file and turn off TAS_BUILD_TESTS when cross-compiling.

```sh
cmake -S . -B build-static -DTAS_STATIC_ONLY=ON
cmake --build build-static --parallel
ctest --test-dir build-static --output-on-failure
```

The default build includes tas-record. It reads raw 16 kHz native PCM16,
left/right interleaved, and writes mono. It pads the last partial block and
trims the output. Use --align for correlated stereo input.

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/tas-record --align < stereo.pcm > mono.pcm
cmake --install build --prefix "$HOME/.local"
```

Use find_package(tas CONFIG REQUIRED) and link to tas::tas or use
add_subdirectory(libtas). Optional codec builds use system packages. On
Debian or Ubuntu, FFmpeg enables decoded-duration checks for 1, 2 and 50
blocks. tas-encode accepts only whole 1280-byte stereo blocks.

```sh
sudo apt-get install pkg-config libspeexdsp-dev libopus-dev ffmpeg
cmake -S . -B build-all -DTAS_WITH_SPEEXDSP=ON -DTAS_WITH_OPUS=ON
cmake --build build-all --parallel
ctest --test-dir build-all --output-on-failure
./build-all/tas-record --align --denoise < stereo.pcm > mono.pcm
./build-all/tas-encode < stereo.pcm > recording.ogg
```

## Zephyr

Enable CONFIG_LIBTAS. Select individual operations in [Kconfig](Kconfig).
Set CONFIG_LIBTAS_PIPELINE=n for direct kernels only. Applications enabling
SpeexDSP or Opus must provide the headers and libraries. For ring ingestion,
use a single consumer and an aligned byte ring sized in whole frames.
Incomplete input stays queued (-EAGAIN). A split frame returns -ENOTSUP.

```sh
west build -p always -b nrf5340dk/nrf5340/cpuapp -d build-arm examples/zephyr_pipeline
ZEPHYR_TOOLCHAIN_VARIANT=host cmake -G Ninja -S tests -B build-sim -DBOARD=native_sim/native/64
cmake --build build-sim --parallel
./build-sim/zephyr/zephyr.exe
```

## License

[Apache-2.0](LICENSE). Optional dependencies retain their own licenses.
