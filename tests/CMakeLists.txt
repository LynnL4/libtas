# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(libtas_tests)

# Include libtas module
set(LIBTAS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Set LIBTAS config variables for CMake conditions
set(CONFIG_LIBTAS_NS 1)
set(CONFIG_LIBTAS_OPUS 0)  # Disabled - requires complex opus build
set(CONFIG_LIBTAS_OGG 1)

# Add libtas source files directly
set(LIBTAS_SOURCES
    ${LIBTAS_DIR}/src/formats.c
    ${LIBTAS_DIR}/src/pipeline.c
    ${LIBTAS_DIR}/src/ops/op_source.c
    ${LIBTAS_DIR}/src/ops/op_sink.c
)

# Conditionally include NS
if(CONFIG_LIBTAS_NS)
    list(APPEND LIBTAS_SOURCES ${LIBTAS_DIR}/src/ops/op_ns.c)
endif()

# Conditionally include Opus
if(CONFIG_LIBTAS_OPUS)
    list(APPEND LIBTAS_SOURCES ${LIBTAS_DIR}/src/ops/op_opus_enc.c)
endif()

# Conditionally include Ogg
if(CONFIG_LIBTAS_OGG)
    list(APPEND LIBTAS_SOURCES ${LIBTAS_DIR}/src/ops/op_ogg_mux.c)
endif()

# Add all test source files from src/ directory
file(GLOB app_sources CONFIGURE_DEPENDS src/*.c)

# Add libtas sources to the build
target_sources(app PRIVATE ${LIBTAS_SOURCES} ${app_sources})

# Add include directories
target_include_directories(app PRIVATE ${LIBTAS_DIR}/include)
target_include_directories(app PRIVATE ${LIBTAS_DIR}/third_party/speexdsp/include)
target_include_directories(app PRIVATE ${LIBTAS_DIR}/third_party/opus-1.6.1/include)

# Define LIBTAS config symbols (since we don't have Kconfig for tests)
target_compile_definitions(app PRIVATE
    CONFIG_LIBTAS=1
    CONFIG_LIBTAS_SAMPLE_RATE=16000
    CONFIG_LIBTAS_FRAME_MS=20
    CONFIG_LIBTAS_RING_SIZE=4096
    CONFIG_LIBTAS_NS=1
    CONFIG_LIBTAS_OPUS=0
    CONFIG_LIBTAS_OGG=1
    CONFIG_TAS_LOG_LEVEL=3
    HEAP_MEM_POOL_SIZE=128000
)
