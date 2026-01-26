# CMakeLists.txt for test_integration

zephyr_library_named(test_integration)
zephyr_library_sources(
    src/test_streaming.c
    src/test_full_pipeline.c
    src/test_memory.c
)
zephyr_library_include_directories(../..)
