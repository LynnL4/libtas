/**
 * @file test_sample.c
 * @brief Sample test for Zephyr
 *
 * Run with: west build -b native_posix tests/test_sample -t run
 */

#include <zephyr/ztest.h>

static void test_sample_basic(void)
{
    zassert_true(true, "This test should always pass");
}

static void test_sample_equality(void)
{
    int a = 5;
    zassert_equal(a, 5, "Value should equal 5");
}

void test_main(void)
{
    ztest_test_suite(sample_tests,
                     ztest_unit_test(test_sample_basic),
                     ztest_unit_test(test_sample_equality));

    ztest_run_test_suite(sample_tests);
}
