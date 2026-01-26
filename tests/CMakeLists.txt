# CMakeLists.txt for libtas tests

# Add test_common first (shared utilities)
add_subdirectory(test_common)

# Add individual test suites
add_subdirectory_ifdef(CONFIG_LIBTAS test_ring)
add_subdirectory_ifdef(CONFIG_LIBTAS test_formats)
add_subdirectory_ifdef(CONFIG_LIBTAS test_pipeline)
add_subdirectory_ifdef(CONFIG_LIBTAS test_operations)
add_subdirectory_ifdef(CONFIG_LIBTAS test_integration)
