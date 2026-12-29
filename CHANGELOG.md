# Changelog

## Unreleased

- Added separate microphone merge, high-pass, integer AGC and soft limiter operations, with standalone kernels for heap-free applications.
- Added host builds, an installable CMake target, PCM and Ogg Opus command-line examples, and Zephyr module discovery.
- Added reusable per-stream workspaces, external PCM storage and a Zephyr ring consumer.
- Preserved resampling phase between frames, validated WAV memory bounds and fixed Ogg packet lacing, start-of-stream packet loss and encoder tail trimming.
- Added deterministic DSP, stream isolation, error handling, ring and decoded-duration tests.

### Migration

Rebuild consumers alongside the library. Public pipeline and operation layouts
changed. Pass output capacity to tas_pipeline_process_frame and read the
returned byte count on success. Optional codecs are off by default. New code
should add its own AGC node and leave SpeexDSP gain control off. Unsupported
operations can return -ENOTSUP. Use tas_add_stream_sink with a configured
Zephyr filesystem for WAV output.
