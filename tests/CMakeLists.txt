# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(libtas_tests)

# Include libtas module
set(LIBTAS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Minimal config - enable source/ogg/resample for testing, disable NS/Opus/Sink
set(CONFIG_LIBTAS_NS 0)
set(CONFIG_LIBTAS_OPUS 0)
set(CONFIG_LIBTAS_OGG 1)
set(CONFIG_LIBTAS_RESAMPLE 1)

# Add libtas source files (core + operations without external dependencies)
set(LIBTAS_SOURCES
    ${LIBTAS_DIR}/src/formats.c
    ${LIBTAS_DIR}/src/pipeline.c
    ${LIBTAS_DIR}/src/ops/op_source.c
    ${LIBTAS_DIR}/src/ops/op_resample.c
)

# Conditionally include features
if(CONFIG_LIBTAS_NS)
    list(APPEND LIBTAS_SOURCES ${LIBTAS_DIR}/src/ops/op_ns.c)
endif()

if(CONFIG_LIBTAS_OPUS)
    list(APPEND LIBTAS_SOURCES ${LIBTAS_DIR}/src/ops/op_opus_enc.c)
endif()

if(CONFIG_LIBTAS_OGG)
    list(APPEND LIBTAS_SOURCES ${LIBTAS_DIR}/src/ops/op_ogg_mux.c)
endif()

# Simple test files
set(TEST_SOURCES
    src/main.c
    src/test_ring_simple.c
    src/test_formats_simple.c
    src/test_pipeline_simple.c
    src/test_operations_simple.c
)

# Add libtas sources to the build
target_sources(app PRIVATE ${LIBTAS_SOURCES} ${TEST_SOURCES})

# Add include directories
target_include_directories(app PRIVATE ${LIBTAS_DIR}/include)

# Define LIBTAS config symbols
target_compile_definitions(app PRIVATE
    CONFIG_LIBTAS=1
    CONFIG_LIBTAS_SAMPLE_RATE=16000
    CONFIG_LIBTAS_FRAME_MS=20
    CONFIG_LIBTAS_RING_SIZE=4096
    CONFIG_LIBTAS_NS=0
    CONFIG_LIBTAS_OPUS=0
    CONFIG_LIBTAS_OGG=1
    CONFIG_LIBTAS_RESAMPLE=1
    CONFIG_TAS_LOG_LEVEL=3
    HEAP_MEM_POOL_SIZE=128000
)
