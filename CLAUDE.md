# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

libtas is a **Tiny Audio Stream Library** for Zephyr RTOS - a lightweight, streaming audio processing library optimized for RAM-constrained MCUs (128KB-512KB). It provides real-time audio processing including noise suppression (SpeexDSP), Opus encoding/decoding, and Ogg container formatting with a pipeline-based zero-copy architecture.

**Key constraints**: Memory-optimized (85KB total for full pipeline), real-time capable, no blocking calls, fixed-point arithmetic preferred.

## Build System

### Zephyr RTOS Build (Only Supported Method)

The library is a Zephyr module that only builds via `west build`.

```bash
# Build for native_posix (PC simulation)
west build -b native_posix
west build -b native_posix -t run

# Build for hardware (e.g., nRF52840DK)
west build -b nrf52840dk
west flash
```

### Module Files

- `module.yml` - Zephyr module configuration
- `Kconfig` - Configuration options (CONFIG_LIBTAS_*)
- `zephyr.cmake` - Build integration using newer API

## Architecture

### Pipeline-Based Processing

The library uses a composable pipeline architecture where audio operations are chained together:

```
Source (WAV/I2S) -> NS -> Opus Enc -> Ogg Mux -> Sink (File/Stream)
```

Each operation in the pipeline:
1. Reads from an input buffer
2. Processes the audio data
3. Writes to an output buffer
4. Passes output to the next operation

### Zero-Copy Ring Buffers

Data passes between operations via ring buffers (`src/pipeline.c`). The ring buffer structure is defined in `include/tas/ring.h` and provides thread-safe, lock-free data passing without memory copying.

### Streaming API (Primary for Real-Time Audio)

Use `tas_pipeline_process_frame()` for frame-by-frame processing (microphone input). This is the recommended API for real-time applications.

Legacy API: `tas_pipeline_process()` - file-based batch processing (deprecated for streaming use).

### Platform Abstraction

Platform-specific code is isolated in `src/port/`:
- `zephyr.c` - Zephyr RTOS implementation only (POSIX support removed)

File I/O supports configurable chunking to minimize flash writes on embedded systems.

### Audio Operations

Located in `src/ops/`:
- `op_source.c` - WAV file reading (~2 KB)
- `op_sink.c` - WAV file writing with chunked I/O (~2 KB)
- `op_ns.c` - Noise suppression using SpeexDSP (~42 KB)
- `op_opus_enc.c` - Opus encoding (~42 KB)
- `op_ogg_mux.c` - Ogg container muxing (~1 KB)

**Note**: Stereo mode for NS downmixes to mono for processing to save ~40KB memory, then duplicates to both channels for output.

## Memory Configuration

Memory is tightly controlled. Configuration is via Kconfig:

| Configuration | Total Memory | Notes |
|---------------|--------------|-------|
| 16kHz/Mono/20ms | ~85 KB | Baseline (NS: 40KB + Opus: 40KB + Buffers: 5KB) |
| 16kHz/Mono/10ms | ~43 KB | 51% savings |
| 8kHz/Mono/20ms | ~63 KB | 27% savings |

Key configuration:
- `CONFIG_LIBTAS_FRAME_MS` - Frame size (10, 20, 30ms)
- `CONFIG_LIBTAS_RING_SIZE` - Ring buffer size
- `CONFIG_LIBTAS_NS` - Enable noise suppression
- `CONFIG_LIBTAS_OPUS` - Enable Opus codec
- `CONFIG_LIBTAS_OGG` - Enable Ogg container

## Directory Structure

```
/home/lht/libtas/
├── include/tas/              # Header files
│   ├── port.h                # Platform abstraction interface
│   ├── config.h              # Compile-time configuration
│   ├── types.h               # Core type definitions
│   ├── pipeline.h            # Pipeline API
│   ├── operation.h           # Operation API
│   ├── formats.h             # Audio format definitions
│   ├── ring.h                # Ring buffer inline implementation
│   └── log.h                 # Logging macros
├── src/
│   ├── formats.c             # Audio format utilities
│   ├── pipeline.c            # Core pipeline implementation
│   ├── ops/                  # Audio operation implementations
│   │   ├── op_source.c
│   │   ├── op_sink.c
│   │   ├── op_ns.c
│   │   ├── op_opus_enc.c
│   │   └── op_ogg_mux.c
│   └── port/
│       └── zephyr.c          # Zephyr platform implementation
├── examples/
│   └── zephyr_demo/          # Zephyr RTOS example
│       ├── src/main.c
│       ├── prj.conf
│       └── CMakeLists.txt
├── module.yml                # Zephyr module config
├── Kconfig                   # Configuration options
├── zephyr.cmake              # Build configuration
└── README.md                 # User-facing documentation
```

## Code Organization

- `src/pipeline.c` - Core pipeline implementation (~256 bytes for structure)
- `src/formats.c` - Audio format utilities (FOURCC, validation)
- `src/ops/` - Audio operation implementations
- `src/port/` - Platform abstraction layer (Zephyr only)

## Development Guidelines

1. **Self-implementation only** - Write original code, reference existing projects for architecture only
2. **Track memory per operation** - Document exact memory usage in each operation header
3. **Test before commit** - Every feature must have tests
4. **No memory leaks** - Verify with valgrind
5. **Compile-time configuration** - Use Kconfig defines for memory tradeoffs

## Common Tasks

### Add a new audio operation

1. Create `src/ops/op_<name>.c`
2. Implement `process()` and `cleanup()` functions
3. Create `tas_add_<name>()` helper function
4. Add operation type to `tas_op_type` enum in `include/tas/types.h`
5. Wire up in `tas_pipeline_add()` switch statement in `src/pipeline.c`
6. Document memory usage

### Build for different memory targets

Adjust Kconfig options:
- `CONFIG_LIBTAS_FRAME_MS` (10ms vs 20ms)
- `CONFIG_LIBTAS_SAMPLE_RATE` (8kHz vs 16kHz)

### Enable/disable features

Use Kconfig options:
- `CONFIG_LIBTAS_NS` - Noise suppression
- `CONFIG_LIBTAS_OPUS` - Opus codec
- `CONFIG_LIBTAS_OGG` - Ogg container

## Platform Support

**Supported**: Zephyr RTOS only
- Native POSIX (for PC testing)
- nRF52840, nRF5340, ESP32, STM32F4/H7, etc.

**Removed**: POSIX/PC platform - Use native_posix for testing instead.

## References

- `README.md` - User-facing documentation, API reference
- `LICENSE` - Apache-2.0
