// L1 Unit Tests for ibex_predictor_select (Adaptive Branch Predictor Selector)
// Tests: reset, increment, decrement, both-agree, saturation, threshold crossing
#include "Vibex_predictor_select.h"
#include "Vibex_predictor_select___024root.h"
#include "verilated.h"
#include "test_common.h"

static uint64_t sim_t = 0;
static VerilatedVcdC* tfp = nullptr;

static void tick(Vibex_predictor_select* d) {
    d->clk_i = 0; d->eval(); if (tfp) tfp->dump(sim_t); sim_t++;
    d->clk_i = 1; d->eval(); if (tfp) tfp->dump(sim_t); sim_t++;
}

static void reset(Vibex_predictor_select* d) {
    d->rst_ni = 0;
    d->update_valid_i = 0;
    d->bht_was_correct_i = 0;
    d->static_was_correct_i = 0;
    tick(d); tick(d);
    d->rst_ni = 1;
    d->eval();
}

static int read_counter(Vibex_predictor_select* d) {
    return d->rootp->ibex_predictor_select__DOT__confidence_counter;
}

static void do_update(Vibex_predictor_select* d, bool bht_correct, bool static_correct) {
    d->update_valid_i = 1;
    d->bht_was_correct_i = bht_correct ? 1 : 0;
    d->static_was_correct_i = static_correct ? 1 : 0;
    tick(d);
    d->update_valid_i = 0;
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    auto* dut = new Vibex_predictor_select;
    tfp = new VerilatedVcdC;
    dut->trace(tfp, 99);
    tfp->open("predictor_select.vcd");

    // Default params: COUNTER_WIDTH=4, THRESHOLD=8, RESET_VAL=7, MAX=15

    // ---- PS-001: Reset ----
    TEST_SECTION("PS-001: Reset State");
    reset(dut);
    TEST_ASSERT_EQ(read_counter(dut), 7, "Counter = THRESHOLD-1 = 7 after reset");
    TEST_ASSERT_EQ(dut->select_bht_o, 0, "select_bht_o = 0 (static preferred) after reset");

    // ---- PS-002: BHT correct, static wrong → increment ----
    TEST_SECTION("PS-002: BHT Correct Increments Counter");
    reset(dut);
    do_update(dut, true, false); // 7 -> 8
    TEST_ASSERT_EQ(read_counter(dut), 8, "Counter 7 + bht_correct -> 8");

    do_update(dut, true, false); // 8 -> 9
    TEST_ASSERT_EQ(read_counter(dut), 9, "Counter 8 + bht_correct -> 9");

    // Now counter > THRESHOLD(8), so select_bht_o should be 1
    TEST_ASSERT_EQ(dut->select_bht_o, 1, "select_bht_o = 1 when counter(9) > threshold(8)");

    // ---- PS-003: Static correct, BHT wrong → decrement ----
    TEST_SECTION("PS-003: Static Correct Decrements Counter");
    reset(dut);
    // First go above threshold
    do_update(dut, true, false); // 7->8
    do_update(dut, true, false); // 8->9
    TEST_ASSERT_EQ(dut->select_bht_o, 1, "BHT selected (counter=9)");

    // Now decrement
    do_update(dut, false, true); // 9->8
    TEST_ASSERT_EQ(read_counter(dut), 8, "Counter 9 - static_correct -> 8");
    TEST_ASSERT_EQ(dut->select_bht_o, 0, "select_bht_o = 0 when counter(8) == threshold(8)");

    do_update(dut, false, true); // 8->7
    TEST_ASSERT_EQ(read_counter(dut), 7, "Counter 8 - static_correct -> 7");

    // ---- PS-004: Both agree → no change ----
    TEST_SECTION("PS-004: Both Agree - No Change");
    reset(dut);
    int before = read_counter(dut);

    do_update(dut, true, true); // both correct
    TEST_ASSERT_EQ(read_counter(dut), before, "Both correct: counter unchanged");

    do_update(dut, false, false); // both wrong
    TEST_ASSERT_EQ(read_counter(dut), before, "Both wrong: counter unchanged");

    // ---- PS-005: Saturation ----
    TEST_SECTION("PS-005: Counter Saturation");
    reset(dut);

    // Saturate high (to 15)
    for (int i = 0; i < 20; i++) do_update(dut, true, false);
    TEST_ASSERT_EQ(read_counter(dut), 15, "Counter saturates at MAX(15)");
    TEST_ASSERT_EQ(dut->select_bht_o, 1, "BHT selected at saturation");

    // Saturate low (to 0)
    reset(dut);
    for (int i = 0; i < 20; i++) do_update(dut, false, true);
    TEST_ASSERT_EQ(read_counter(dut), 0, "Counter saturates at 0");
    TEST_ASSERT_EQ(dut->select_bht_o, 0, "Static selected at floor");

    // ---- PS-006: Threshold crossing ----
    TEST_SECTION("PS-006: Threshold Crossing Behavior");
    reset(dut);  // counter = 7
    TEST_ASSERT_EQ(dut->select_bht_o, 0, "At 7: static");

    do_update(dut, true, false); // 7 -> 8
    // select_bht_o = (counter > 8) = (8 > 8) = 0
    TEST_ASSERT_EQ(dut->select_bht_o, 0, "At 8: still static (need > threshold)");

    do_update(dut, true, false); // 8 -> 9
    TEST_ASSERT_EQ(dut->select_bht_o, 1, "At 9: BHT (counter > threshold)");

    do_update(dut, false, true); // 9 -> 8
    TEST_ASSERT_EQ(dut->select_bht_o, 0, "Back to 8: static again");

    // ---- PS-007: Update valid gating ----
    TEST_SECTION("PS-007: Update Valid Gating");
    reset(dut);
    int val_before = read_counter(dut);
    dut->update_valid_i = 0;
    dut->bht_was_correct_i = 1;
    dut->static_was_correct_i = 0;
    tick(dut);
    TEST_ASSERT_EQ(read_counter(dut), val_before, "No update when update_valid_i=0");

    tfp->close();
    delete dut;
    printf("\n  Waveform: predictor_select.vcd (open with GTKWave)\n");
    return print_summary("L1 Predictor Select Unit Tests");
}
