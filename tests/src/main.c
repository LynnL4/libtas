/**
 * @file main.c
 * @brief Main test runner for libtas tests
 *
 * Note: In Zephyr 4.x, ztest automatically discovers and runs all
 * registered test suites. No manual test_main() implementation needed.
 */

#include <zephyr/ztest.h>

/* Empty - ztest framework handles everything */
void test_main(void)
{
    /* ztest runs all registered suites automatically */
}
