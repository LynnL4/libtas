# libtas - Tiny Audio Stream Library

> A lightweight, streaming audio processing library for Zephyr RTOS
>
> **Core focus**: Stream processing + Minimal memory footprint

## Features

- **Audio Preprocessing**: Noise Suppression (NS), Dereverb, Automatic Gain Control (AGC)
- **Audio Encoding**: Opus encode/decode
- **Container Format**: Ogg encapsulation
- **Pipeline Architecture**: Composable processing chain
- **Zero-Copy**: Ring buffer data passing between operations
- **Streaming API**: Frame-by-frame processing for real-time audio (microphone input)
- **Platform File I/O**: Buffered file writes with configurable chunking
- **Minimal Memory**: Optimized for RAM-constrained MCUs (128KB-512KB)
- **Real-Time**: Fixed processing time, no blocking calls

## Implementation Status

### Phase 1: Foundation ✅
- [x] Core headers (types.h, ring.h, pipeline.h, operation.h, formats.h, config.h, port.h)
- [x] Ring buffer implementation (inline in ring.h)
- [x] Pipeline core (pipeline.c, formats.c)
- [x] Platform abstraction (Zephyr)
- [x] Build system (zephyr.cmake)
- [x] Documentation (LICENSE, README, CLAUDE.md)

### Phase 2: Core Operations ✅
- [x] op_source.c - WAV file reading (~2 KB)
- [x] op_sink.c - WAV file writing (~2 KB)
- [x] op_ns.c - Noise suppression (~42 KB with SpeexDSP)
- [x] op_opus_enc.c - Opus encoding (~42 KB)
- [x] op_ogg_mux.c - Ogg muxing (~1 KB)

### Phase 3: Zephyr Integration ✅
- [x] Zephyr platform files (Kconfig, zephyr.cmake, module.yml)
- [x] Zephyr demo application (libtas/examples/zephyr_demo/)

### Phase 4: Streaming API ✅
- [x] Streaming frame-by-frame processing (tas_pipeline_process_frame)
- [x] Platform file I/O with configurable chunking

### Phase 5: Advanced Features (TODO)
- [ ] op_resample.c - Resampling (8k ↔ 16k)
- [ ] op_volume.c - Volume control
- [ ] op_vad.c - Voice Activity Detection
- [ ] ARM Helium/MVE optimizations for Cortex-M33
- [ ] Performance benchmarks

## Memory Usage

| Configuration | Total Memory | Savings |
|---------------|--------------|---------|
| 16kHz/Mono/20ms | ~85 KB | baseline |
| 16kHz/Mono/10ms | ~43 KB | 51% |
| 8kHz/Mono/20ms | ~63 KB | 27% |

Breakdown (16kHz, mono, 20ms frame):
- SpeexDSP NS: ~40 KB (includes dereverb, AGC, VAD)
- Opus Encoder: ~40 KB
- Ring Buffers: ~5 KB

## Quick Start

### Prerequisites

```bash
# Install Zephyr SDK and dependencies
west init -m https://github.com/zephyrproject-rtos/zephyr
cd zephyr
west update
west zephyr-export
pip install -r scripts/requirements.txt
```

### Adding libtas to Your Project

Add to your `west.yml` manifest:

```yaml
manifest:
  projects:
    - name: libtas
      path: modules/libtas
      url: https://github.com/your-org/libtas
      revision: main
    - name: speexdsp
      url-base: https://github.com/xiph/speexdsp
      revision: speexdsp-1.2.1
      path: modules/speexdsp
    - name: opus
      url-base: https://opus-codec.org/opus
      revision: v1.6.1
      path: modules/opus

  self:
    west-commands: - zephyr/west-commands.yml
```

### Building

```bash
# Build for native_posix (PC testing)
west build -b native_posix
west build -b native_posix -t run

# Build for hardware (e.g., nRF52840DK)
west build -b nrf52840dk
west flash
```

## API Reference

### Streaming API (Recommended for Real-Time Audio)

| Function | Description |
|----------|-------------|
| `tas_pipeline_process_frame()` | Process one frame through pipeline |
| `tas_pipeline_process_stream()` | Process and get output pointer (zero-copy) |
| `tas_add_stream_source()` | Add streaming audio source (callback-based) |
| `tas_add_stream_sink()` | Add streaming audio sink with chunking |
| `tas_port_file_open()` | Open file with configurable chunking |
| `tas_port_file_write()` | Write data (with automatic chunking) |
| `tas_port_file_close()` | Close and flush buffered data |

### Streaming Example

```c
#include <tas/types.h>
#include <tas/operation.h>
#include <tas/pipeline.h>

void process_streaming_audio(void)
{
    struct tas_pipeline pipeline;
    struct tas_sink_config sink_config;
    int16_t frame[640];  // 20ms @ 16kHz mono = 320 samples * 2 bytes
    size_t output_size;

    // Initialize pipeline (no source for streaming mode)
    tas_pipeline_init(&pipeline, TAS_FMT_PCM16, 16000, 1, NULL, 0);

    // Add streaming sink with 16KB write chunking
    sink_config.sample_rate = 16000;
    sink_config.channels = 1;
    sink_config.frame_ms = 20;
    sink_config.write_chunk_size = 16384;  // Write every 16KB
    sink_config.user_data = NULL;
    tas_add_stream_sink(&pipeline, &sink_config, "output.wav");

    // Process frames (e.g., from microphone)
    for (int i = 0; i < 100; i++) {
        // Get audio frame from microphone...
        // capture_mic_frame(frame, sizeof(frame));

        // Process frame
        output_size = sizeof(frame);
        tas_pipeline_process_frame(&pipeline,
                                   (const uint8_t *)frame,
                                   sizeof(frame),
                                   (uint8_t *)frame,
                                   &output_size);
    }

    tas_pipeline_free(&pipeline);
}
```

### Audio Operations

| Function | Memory | Description |
|----------|--------|-------------|
| `tas_add_stream_source()` | ~1 KB | Streaming audio source (microphone) |
| `tas_add_stream_sink()` | ~2 KB | Streaming audio sink with chunking |
| `tas_add_source()` | ~2 KB | Audio source (WAV file) |
| `tas_add_sink()` | ~2 KB | Audio sink (WAV file) |
| `tas_add_ns()` | ~42 KB | Noise suppression |
| `tas_add_opus_enc()` | ~42 KB | Opus encoder |
| `tas_add_ogg_mux()` | ~1 KB | Ogg muxer |

## Configuration

### Kconfig Options (prj.conf)

```ini
# Enable libtas
CONFIG_LIBTAS=y

# Audio configuration
CONFIG_LIBTAS_SAMPLE_RATE=16000
CONFIG_LIBTAS_FRAME_MS=20
CONFIG_LIBTAS_RING_SIZE=4096

# Optional features
CONFIG_LIBTAS_NS=y
CONFIG_LIBTAS_OPUS=y
CONFIG_LIBTAS_OGG=y

# Logging
CONFIG_TAS_LOG_LEVEL=2

# Dependencies (auto-selected)
CONFIG_SPEEXDSP=y
CONFIG_OPUS=y
CONFIG_HEAP_MEM_POOL=y
```

## Supported Platforms

| Platform | RAM | Notes |
|----------|-----|-------|
| nRF52840 | 256 KB | Primary target (Cortex-M4) |
| nRF5340 | 512 KB | High-end (Cortex-M33, Helium) |
| ESP32 | 520 KB | Popular option |
| STM32F4 | 128-192 KB | RAM constrained (use 10ms frames) |
| STM32H7 | 512+ KB | High-end (Cortex-M7, NEON) |

## Directory Structure

```
/home/lht/libtas/
├── include/tas/              # Header files
│   ├── port.h
│   ├── config.h
│   ├── types.h
│   ├── pipeline.h
│   ├── operation.h
│   ├── formats.h
│   ├── ring.h
│   └── log.h
├── src/
│   ├── formats.c
│   ├── pipeline.c
│   ├── ops/
│   │   ├── op_source.c
│   │   ├── op_sink.c
│   │   ├── op_ns.c
│   │   ├── op_opus_enc.c
│   │   └── op_ogg_mux.c
│   └── port/
│       └── zephyr.c          # Zephyr platform implementation
├── examples/
│   ├── zephyr_demo/          # Zephyr example application
│   ├── full_demo/
│   ├── stereo_test/
│   └── wav_test/
├── module.yml                # Zephyr module config
├── Kconfig                   # Configuration options
├── zephyr.cmake              # Build configuration
└── README.md
```

## Third-Party Libraries

| Library | Purpose | License |
|---------|---------|--------|
| SpeexDSP | NS, AGC, Dereverb, VAD | BSD-3-Clause |
| libopus | Opus encode/decode | BSD-3-Clause |

## License

Apache-2.0

## Contributing

Contributions are welcome! Please see [CLAUDE.md](CLAUDE.md) for development guidelines.

## References

- [Opus Codec API](https://opus-codec.org/docs/)
- [Ogg Encapsulation Specification](https://xiph.org/ogg/doc/)
- [Zephyr Audio Subsystem](https://docs.zephyrproject.org/latest/hardware/peripherals/audio/)
- [SpeexDSP Documentation](https://www.speex.org/docs/)
