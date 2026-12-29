# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20)
list(APPEND ZEPHYR_EXTRA_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/..)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(libtas_tests)
target_sources(app PRIVATE
    src/test_ring_simple.c src/test_formats_simple.c
    src/test_pipeline_simple.c src/test_operations_simple.c
    src/test_voice_pipeline.c)
