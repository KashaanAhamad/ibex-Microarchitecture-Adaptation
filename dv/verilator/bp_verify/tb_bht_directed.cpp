// L2 Directed Pattern Tests for ibex_bht
// Tests: always-taken, always-not-taken, alternating, random, phase change
#include "Vibex_bht.h"
#include "Vibex_bht___024root.h"
#include "verilated.h"
#include "test_common.h"
#include <cstdlib>

static uint64_t sim_t = 0;
static VerilatedVcdC* tfp = nullptr;

static void tick(Vibex_bht* d) {
    d->clk_i = 0; d->eval(); if (tfp) tfp->dump(sim_t); sim_t++;
    d->clk_i = 1; d->eval(); if (tfp) tfp->dump(sim_t); sim_t++;
}

static void reset(Vibex_bht* d) {
    d->rst_ni = 0;
    d->update_valid_i = 0;
    d->pc_i = 0;
    d->update_pc_i = 0;
    d->actual_taken_i = 0;
    tick(d); tick(d);
    d->rst_ni = 1;
    d->eval();
}

static uint32_t pc_for(int idx) { return (uint32_t)(idx << 2); }

static bool predict(Vibex_bht* d, uint32_t pc) {
    d->pc_i = pc;
    d->eval();
    return d->predict_taken_o != 0;
}

static void update(Vibex_bht* d, uint32_t pc, bool taken) {
    d->update_valid_i = 1;
    d->update_pc_i = pc;
    d->actual_taken_i = taken ? 1 : 0;
    tick(d);
    d->update_valid_i = 0;
}

// Run N branches with a pattern, return (correct predictions, total)
struct Stats { int correct; int total; };

static Stats run_pattern(Vibex_bht* d, uint32_t pc, const bool* pattern, int n) {
    Stats s = {0, 0};
    for (int i = 0; i < n; i++) {
        bool pred = predict(d, pc);
        bool actual = pattern[i];
        if (pred == actual) s.correct++;
        s.total++;
        update(d, pc, actual);
    }
    return s;
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    auto* dut = new Vibex_bht;
    tfp = new VerilatedVcdC;
    dut->trace(tfp, 99);
    tfp->open("bht_directed.vcd");

    // ---- BHT-D01: Always Taken ----
    TEST_SECTION("BHT-D01: Always Taken Pattern (100 branches)");
    reset(dut);
    {
        bool pattern[100];
        for (int i = 0; i < 100; i++) pattern[i] = true;
        Stats s = run_pattern(dut, pc_for(0), pattern, 100);
        printf("    Accuracy: %d/%d (%.1f%%)\n", s.correct, s.total,
               100.0 * s.correct / s.total);
        // After warmup (2 cycles from 01->10->11), should predict correctly
        // First prediction: state=01, predict=NT, actual=T → wrong
        // After 1st update: state=10, predict=T → correct from here
        TEST_ASSERT(s.correct >= 98, "Always-taken accuracy >= 98%");
    }

    // ---- BHT-D02: Always Not Taken ----
    TEST_SECTION("BHT-D02: Always Not Taken Pattern (100 branches)");
    reset(dut);
    {
        bool pattern[100];
        for (int i = 0; i < 100; i++) pattern[i] = false;
        Stats s = run_pattern(dut, pc_for(1), pattern, 100);
        printf("    Accuracy: %d/%d (%.1f%%)\n", s.correct, s.total,
               100.0 * s.correct / s.total);
        // Reset state=01 (weakly NT), predict NT → correct from start
        // After 1st NT: state=00, still predict NT → all correct
        TEST_ASSERT(s.correct == 100, "Always-not-taken accuracy = 100%");
    }

    // ---- BHT-D03: Alternating T-NT ----
    TEST_SECTION("BHT-D03: Alternating T/NT Pattern (100 branches)");
    reset(dut);
    {
        bool pattern[100];
        for (int i = 0; i < 100; i++) pattern[i] = (i % 2 == 0);
        Stats s = run_pattern(dut, pc_for(2), pattern, 100);
        printf("    Accuracy: %d/%d (%.1f%%)\n", s.correct, s.total,
               100.0 * s.correct / s.total);
        // 2-bit counter oscillates 01↔10, prediction always lags → 0% accuracy
        // This is a known weakness of simple 2-bit saturating counters
        TEST_ASSERT(s.correct <= 60, "Alternating accuracy <= 60% (expected BHT weakness)");
        TEST_ASSERT(s.correct >= 0,  "Alternating accuracy >= 0% (documents known weakness)");
    }

    // ---- BHT-D04: Random Pattern ----
    TEST_SECTION("BHT-D04: Random Branch Pattern (500 branches)");
    reset(dut);
    {
        srand(42);
        bool pattern[500];
        for (int i = 0; i < 500; i++) pattern[i] = (rand() % 2 == 0);
        Stats s = run_pattern(dut, pc_for(3), pattern, 500);
        printf("    Accuracy: %d/%d (%.1f%%)\n", s.correct, s.total,
               100.0 * s.correct / s.total);
        // For random 50/50, accuracy should be around 40-60%
        TEST_ASSERT(s.correct >= 150, "Random accuracy >= 30% (sanity)");
        TEST_ASSERT(s.correct <= 400, "Random accuracy <= 80% (sanity)");
    }

    // ---- BHT-D05: Phase Change ----
    TEST_SECTION("BHT-D05: Phase Change (50 taken, then 50 not-taken)");
    reset(dut);
    {
        bool pattern[100];
        for (int i = 0; i < 50; i++) pattern[i] = true;
        for (int i = 50; i < 100; i++) pattern[i] = false;
        Stats s = run_pattern(dut, pc_for(4), pattern, 100);
        printf("    Accuracy: %d/%d (%.1f%%)\n", s.correct, s.total,
               100.0 * s.correct / s.total);
        // Phase 1: ~49/50 correct (miss first one from 01)
        // Phase 2: 2 misses (11→10 wrong, 10→01 wrong), then 48 correct
        TEST_ASSERT(s.correct >= 93, "Phase change accuracy >= 93%");
    }

    // ---- BHT-D06: Multiple PC Streams ----
    TEST_SECTION("BHT-D06: Interleaved PC Streams");
    reset(dut);
    {
        uint32_t pc_a = pc_for(10);
        uint32_t pc_b = pc_for(11);

        // Train A to always-taken, B to always-not-taken
        for (int i = 0; i < 20; i++) {
            update(dut, pc_a, true);
            update(dut, pc_b, false);
        }

        TEST_ASSERT(predict(dut, pc_a),  "Stream A: predict taken");
        TEST_ASSERT(!predict(dut, pc_b), "Stream B: predict not-taken");

        // Verify they track independently — update A to NT shouldn't affect B
        update(dut, pc_a, false); // 11->10
        update(dut, pc_a, false); // 10->01
        TEST_ASSERT(!predict(dut, pc_a), "Stream A reversed to not-taken");
        TEST_ASSERT(!predict(dut, pc_b), "Stream B still not-taken (independent)");
    }

    // ---- BHT-D07: Biased 75/25 Pattern ----
    TEST_SECTION("BHT-D07: Biased 75% Taken Pattern (200 branches)");
    reset(dut);
    {
        srand(123);
        bool pattern[200];
        for (int i = 0; i < 200; i++) pattern[i] = (rand() % 4 != 0); // 75% taken
        Stats s = run_pattern(dut, pc_for(6), pattern, 200);
        printf("    Accuracy: %d/%d (%.1f%%)\n", s.correct, s.total,
               100.0 * s.correct / s.total);
        // BHT should lean toward taken, giving better than random accuracy
        TEST_ASSERT(s.correct >= 120, "75/25 bias accuracy >= 60%");
    }

    tfp->close();
    delete dut;
    printf("\n  Waveform: bht_directed.vcd (open with GTKWave)\n");
    return print_summary("L2 BHT Directed Pattern Tests");
}
