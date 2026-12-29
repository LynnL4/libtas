# libtas · Tiny Audio Stream

[中文说明](README.zh-CN.md) · [Contributing](CONTRIBUTING.md) · [Changes](CHANGELOG.md)

libtas is a C11 library for frame-by-frame audio on microcontrollers and hosts.
Choose operations in application code. Each node validates the incoming format,
owns its state, and declares the output format for the next node.

A recorder with two microphones might use this chain.

```text
stereo PCM16 → mic_merge → highpass → [ns] → agc → limiter → mono PCM16
                                                          → [Opus → Ogg]
```

A mono input can start directly at AGC. A build without a heap can call the same
integer kernels from [tas/dsp.h](include/tas/dsp.h) with caller-owned state.
The [Zephyr example](examples/zephyr/src/main.c) demonstrates this path.

## Build and test

A C11 compiler and CMake 3.21 or newer suffice for the default library.
Python 3 enables the CLI tests. The default build has no codec dependencies.

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/tas-record < stereo.pcm > mono.pcm
```

Both files contain raw native-endian signed PCM16 at 16 kHz, without a WAV header.
Input samples alternate left and right. The recorder pads a final partial frame
and trims its output to the original duration.

For optional SpeexDSP and Opus support, install their development packages and
pkg-config. On Debian or Ubuntu use the following commands. FFmpeg enables the
decoded-duration tests for 1, 2 and 50 frames.

```sh
sudo apt-get install pkg-config libspeexdsp-dev libopus-dev ffmpeg
cmake -S . -B build-all -DTAS_WITH_SPEEXDSP=ON -DTAS_WITH_OPUS=ON
cmake --build build-all --parallel
ctest --test-dir build-all --output-on-failure
./build-all/tas-record --denoise < stereo.pcm > mono.pcm
./build-all/tas-encode < stereo.pcm > recording.ogg
```

[tas-encode](examples/encode.c) accepts whole stereo frames (1280 bytes each).
It adds noise suppression when built with SpeexDSP. Call `tas_ogg_finalize`
after the final packet to flush Opus lookahead and write the end page.

## Compose a stream

This function constructs a mono stream with just AGC. Initialize once, call
`tas_pipeline_process_stream` once per frame, then call `tas_pipeline_free`.

```c
#include <tas/pipeline.h>

int start(struct tas_pipeline *p)
{
    int rc = tas_pipeline_init(p, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    if (rc) return rc;
    rc = tas_add_agc(p, 6000, 200, 4096);
    if (!rc) rc = tas_pipeline_alloc(p);
    if (rc) tas_pipeline_free(p);
    return rc;
}
```

See [record.c](examples/record.c) for the complete loop with multiple operations
and caller-provided storage. Pipeline sizes are in **bytes**. Input PCM must be
aligned for int16_t. Borrowed output is valid until the next process,
reconfiguration, finalize, reset or free. Use `tas_pipeline_process_frame` for
a copy into your own output buffer. Serialize access to each stream.

| Operation | Input → output | Behavior |
| --- | --- | --- |
| mic_merge | Stereo → mono | Optional correlation over 5 ms estimates −1, 0, or +1 sample of delay. For closely spaced microphones. |
| highpass | Mono → mono | First-order DC blocker near 100 Hz. |
| ns | PCM16 → PCM16 | Optional SpeexDSP. Legacy stereo mode duplicates a processed mono mix. |
| agc | Mono → mono | Peak envelope, noise gate for gain increases, gain ramp and frame peak guard. Target and gate use PCM units. Q8 gain 256 means 1×. |
| limiter | Mono → mono | Stateless soft knee starting at 26000. |
| resample | PCM16 → PCM16 | Linear interpolation with one sample of history. Filter before downsampling when alias rejection matters. |
| opus_enc / ogg_mux | PCM16 → Opus → Ogg | Optional libopus encoder and built-in Ogg writer. |

The four integer DSP operations use **16 kHz, 20 ms PCM16**. Each mono frame
has 320 samples. The portable implementation uses scalar C. Device cycle counts,
Helium acceleration and listening quality have not been benchmarked.

## Memory and Zephyr

The pipeline allocates nodes at setup. `tas_pipeline_alloc` reserves up to two
alternating frame buffers before processing. In-place nodes reuse the current
buffer. [record.c](examples/record.c) supplies one 640-byte mono workspace
in addition to its stereo input. Count node storage, stack, codec and backend
memory separately. The default pipeline needs a heap even with external buffers.

Use a configured Zephyr workspace with the toolchain installed. The sample and
tests register this repository through ZEPHYR_EXTRA_MODULES.

```sh
west build -p always -b nrf5340dk/nrf5340/cpuapp -d build-arm examples/zephyr
ZEPHYR_TOOLCHAIN_VARIANT=host cmake -G Ninja -S tests -B build-sim -DBOARD=native_sim/native/64
cmake --build build-sim --parallel
./build-sim/zephyr/zephyr.exe
```

Enable CONFIG_LIBTAS. Set CONFIG_LIBTAS_PIPELINE=n for direct DSP only.
MIC_MERGE, HIGHPASS, AGC and LIMITER have individual CONFIG_LIBTAS_ switches.
Set CONFIG_LIBTAS_NS or CONFIG_LIBTAS_OPUS only when your application supplies
the respective headers and libraries. For a Zephyr byte ring use an aligned
whole-frame capacity and one consumer. Incomplete frames remain queued
(-EAGAIN). A frame split at the wrap point returns -ENOTSUP.

## Install

```sh
cmake --install build --prefix "$HOME/.local"
```

Use `find_package(tas CONFIG REQUIRED)` and link to `tas::tas`, or use
`add_subdirectory(libtas)`. Default builds use the sources under src.
Historical third_party content is excluded from source distributions.

## License

[Apache-2.0](LICENSE). Optional dependencies retain their own licenses.
