#ifndef TEST_COMMON_H
#define TEST_COMMON_H

#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include "verilated_vcd_c.h"

// Terminal colors
#define CLR_RED     "\033[1;31m"
#define CLR_GREEN   "\033[1;32m"
#define CLR_YELLOW  "\033[1;33m"
#define CLR_CYAN    "\033[1;36m"
#define CLR_RESET   "\033[0m"

static int g_pass = 0;
static int g_fail = 0;
static int g_total = 0;

#define TEST_ASSERT(cond, msg) do { \
    g_total++; \
    if (!(cond)) { \
        printf(CLR_RED "  FAIL: %s" CLR_RESET " [%s:%d]\n", (msg), __FILE__, __LINE__); \
        g_fail++; \
    } else { \
        printf(CLR_GREEN "  PASS: %s" CLR_RESET "\n", (msg)); \
        g_pass++; \
    } \
} while(0)

#define TEST_ASSERT_EQ(actual, expected, msg) do { \
    g_total++; \
    if ((actual) != (expected)) { \
        printf(CLR_RED "  FAIL: %s (got %ld, expected %ld)" CLR_RESET " [%s:%d]\n", \
               (msg), (long)(actual), (long)(expected), __FILE__, __LINE__); \
        g_fail++; \
    } else { \
        printf(CLR_GREEN "  PASS: %s" CLR_RESET "\n", (msg)); \
        g_pass++; \
    } \
} while(0)

#define TEST_SECTION(name) \
    printf(CLR_CYAN "\n--- %s ---" CLR_RESET "\n", (name))

static int print_summary(const char* suite) {
    printf("\n" CLR_CYAN "====================================" CLR_RESET "\n");
    printf(CLR_CYAN " %s" CLR_RESET "\n", suite);
    printf(CLR_CYAN "====================================" CLR_RESET "\n");
    printf(" Total:  %d\n", g_total);
    printf(CLR_GREEN " Passed: %d" CLR_RESET "\n", g_pass);
    if (g_fail > 0)
        printf(CLR_RED " Failed: %d" CLR_RESET "\n", g_fail);
    else
        printf(" Failed: 0\n");
    printf(CLR_CYAN "====================================" CLR_RESET "\n");
    if (g_fail > 0) {
        printf(CLR_RED " RESULT: SOME TESTS FAILED" CLR_RESET "\n");
        return 1;
    }
    printf(CLR_GREEN " RESULT: ALL TESTS PASSED" CLR_RESET "\n");
    return 0;
}

// Clock helper: toggle clock low->high, call eval between
template<typename DUT>
void tick(DUT* dut, uint64_t& t) {
    dut->clk_i = 0; dut->eval();
    t++;
    dut->clk_i = 1; dut->eval();
    t++;
}

// Clock helper for PMU (uses clk instead of clk_i)
template<typename DUT>
void tick_pmu(DUT* dut, uint64_t& t) {
    dut->clk = 0; dut->eval();
    t++;
    dut->clk = 1; dut->eval();
    t++;
}

#endif // TEST_COMMON_H
