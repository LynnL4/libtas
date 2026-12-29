# Contributing to libtas

Start with the default build in [README.md](README.md). Include the input
format, frame length, operation order and expected behavior in a bug report.
A small deterministic synthetic input makes a useful regression test. Keep
private recordings, vendor build trees and generated binaries out of patches.

## Adding an operation

1. State the accepted input and produced output formats. Validate before appending a node. A rejected configuration must leave the existing chain usable.
2. Put portable arithmetic in src/dsp and the pipeline adapter in src/ops. Keep application-specific combinations in examples. Give each stream its own state.
3. Set data_size to the maximum output bytes. Mark in_place only when the implementation is safe with identical input and output pointers. Reserve memory during setup. Release backend resources in cleanup. The pipeline frees heap-backed nodes and rewinds arena storage. Reject arena mode for operations requiring external allocations.
4. Add the typed API, enum dispatch, relevant CMake and Kconfig switches, and a small example. Record changes to public structure layout in the changelog.
5. Test invalid input, multiple frames, two concurrent instances, reset, extreme samples and the relevant buffer capacities. Include memory figures with compiler, target and measurement scope for optimizations.

## Checks

Run CTest with optional codecs both disabled and enabled. Use Python 3 and FFmpeg
for the CLI round trip. For memory and undefined-behavior checks on Linux use

```sh
CC=clang CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all" \
  cmake -S . -B build-san -DTAS_WITH_SPEEXDSP=ON -DTAS_WITH_OPUS=ON
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure
git diff --check
```

Run the native_sim tests described in the README for Zephyr or streaming
changes. The active Zephyr test list is in tests/CMakeLists.txt. Older
experimental fixtures outside that list are not included in coverage.
Please state which platforms you ran and distinguish compilation from hardware
measurements. Contributions use the project's Apache-2.0 license.
