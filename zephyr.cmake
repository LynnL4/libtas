# Zephyr CMakeLists.txt for libtas

if(CONFIG_LIBTAS)

zephyr_library_named(tas)

# Core source files
zephyr_library_sources(
    src/formats.c
    src/pipeline.c
)

# Operations - always included
zephyr_library_sources(
    src/ops/op_source.c
    src/ops/op_sink.c
)

# Optional operations
if(CONFIG_LIBTAS_NS)
  zephyr_library_sources(src/ops/op_ns.c)
  zephyr_library_include_directories(third_party/speexdsp/include)
endif()

if(CONFIG_LIBTAS_OPUS)
  zephyr_library_sources(src/ops/op_opus_enc.c)
  zephyr_library_include_directories(third_party/opus-1.6.1/include)
endif()

if(CONFIG_LIBTAS_OGG)
  zephyr_library_sources(src/ops/op_ogg_mux.c)
endif()

if(CONFIG_LIBTAS_RESAMPLE)
  zephyr_library_sources(src/ops/op_resample.c)
endif()

# Include directories
zephyr_library_include_directories(include)

# Compiler definitions - map CONFIG_LIBTAS_* to TAS_CONFIG_*
zephyr_compile_definitions(
    TAS_CONFIG_SAMPLE_RATE=${CONFIG_LIBTAS_SAMPLE_RATE}
    TAS_CONFIG_FRAME_MS=${CONFIG_LIBTAS_FRAME_MS}
    TAS_CONFIG_RING_SIZE=${CONFIG_LIBTAS_RING_SIZE}
    TAS_CONFIG_ENABLE_NS=${CONFIG_LIBTAS_NS}
    TAS_CONFIG_ENABLE_OPUS=${CONFIG_LIBTAS_OPUS}
    TAS_CONFIG_ENABLE_OGG=${CONFIG_LIBTAS_OGG}
)

# Log level mapping
zephyr_compile_definitions(
    TAS_LOG_LEVEL=${CONFIG_TAS_LOG_LEVEL}
)

endif()
