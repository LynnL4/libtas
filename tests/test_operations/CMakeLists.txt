# CMakeLists.txt for test_operations

zephyr_library_named(test_operations)
zephyr_library_sources(
    src/test_op_source.c
    src/test_op_sink.c
    src/test_op_ns.c
    src/test_op_opus_enc.c
    src/test_op_ogg_mux.c
)
zephyr_library_include_directories(../..)
