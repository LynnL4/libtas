# CMakeLists.txt for test_ring

zephyr_library_named(test_ring)
zephyr_library_sources(src/test_ring.c)
zephyr_library_include_directories(../..)
