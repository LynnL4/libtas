# CMakeLists.txt for test_pipeline

zephyr_library_named(test_pipeline)
zephyr_library_sources(src/test_pipeline.c)
zephyr_library_include_directories(../..)
