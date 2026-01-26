# Pipeline tests

cmake_minimum_required(VERSION 3.20)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(test_pipeline)

target_sources(app PRIVATE src/test_pipeline.c)
