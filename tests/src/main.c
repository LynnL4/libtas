/**
 * @file main.c
 * @brief Main test runner for libtas tests
 */

#include <zephyr/ztest.h>

void test_main(void)
{
    /* Run all registered test suites */
    ztest_run_test_suites(NULL, false, 0, 0);
}
