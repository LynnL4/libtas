# Sample test

cmake_minimum_required(VERSION 3.20)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(test_sample)

target_sources(app PRIVATE src/test_sample.c)
