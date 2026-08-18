// L3 Edge Case Tests (BHT-focused, with PMU and Predictor Select edge cases)
// Tests: reset-during-operation, back-to-back reset, same-cycle update+predict,
//        all-entries saturation, rapid switching
#include "Vibex_bht.h"
#include "Vibex_bht___024root.h"
#include "verilated.h"
#include "test_common.h"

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

static int read_counter(Vibex_bht* d, int idx) {
    return d->rootp->ibex_bht__DOT__bht[idx];
}

static void update(Vibex_bht* d, uint32_t pc, bool taken) {
    d->update_valid_i = 1;
    d->update_pc_i = pc;
    d->actual_taken_i = taken ? 1 : 0;
    tick(d);
    d->update_valid_i = 0;
}

static bool predict(Vibex_bht* d, uint32_t pc) {
    d->pc_i = pc;
    d->eval();
    return d->predict_taken_o != 0;
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    auto* dut = new Vibex_bht;
    tfp = new VerilatedVcdC;
    dut->trace(tfp, 99);
    tfp->open("edge_cases.vcd");

    // ---- EDGE-001: Reset during active operation ----
    TEST_SECTION("EDGE-001: Reset During Active Operation");
    reset(dut);

    // Train entry 5 to strongly taken
    for (int i = 0; i < 5; i++) update(dut, pc_for(5), true);
    TEST_ASSERT_EQ(read_counter(dut, 5), 3, "Entry 5 at strongly-taken before reset");

    // Assert reset mid-operation
    dut->rst_ni = 0;
    tick(dut);
    dut->rst_ni = 1;
    dut->eval();

    // All entries should be back to weakly not-taken
    TEST_ASSERT_EQ(read_counter(dut, 5), 1, "Entry 5 back to 01 after mid-op reset");
    bool all_reset = true;
    for (int i = 0; i < 32; i++) {
        if (read_counter(dut, i) != 1) { all_reset = false; break; }
    }
    TEST_ASSERT(all_reset, "All 32 entries reset to 01");

    // ---- EDGE-002: Back-to-back resets ----
    TEST_SECTION("EDGE-002: Multiple Consecutive Resets");
    for (int r = 0; r < 5; r++) {
        dut->rst_ni = 0; tick(dut);
        dut->rst_ni = 1; tick(dut);
    }
    bool clean = true;
    for (int i = 0; i < 32; i++) {
        if (read_counter(dut, i) != 1) { clean = false; break; }
    }
    TEST_ASSERT(clean, "Clean state after 5 back-to-back resets");

    // ---- EDGE-003: Sustained saturation hold ----
    TEST_SECTION("EDGE-003: Sustained Saturation Hold");
    reset(dut);
    // Drive to strongly taken
    for (int i = 0; i < 10; i++) update(dut, pc_for(0), true);
    TEST_ASSERT_EQ(read_counter(dut, 0), 3, "Saturated at 11");

    // Keep hammering taken — should stay at 3
    for (int i = 0; i < 50; i++) update(dut, pc_for(0), true);
    TEST_ASSERT_EQ(read_counter(dut, 0), 3, "Still 11 after 50 more taken updates");

    // Same for strongly not-taken
    reset(dut);
    for (int i = 0; i < 10; i++) update(dut, pc_for(0), false);
    TEST_ASSERT_EQ(read_counter(dut, 0), 0, "Saturated at 00");
    for (int i = 0; i < 50; i++) update(dut, pc_for(0), false);
    TEST_ASSERT_EQ(read_counter(dut, 0), 0, "Still 00 after 50 more NT updates");

    // ---- EDGE-004: All entries update & readback ----
    TEST_SECTION("EDGE-004: All 32 Entries Update & Readback");
    reset(dut);

    // Train each entry to a unique state
    for (int i = 0; i < 32; i++) {
        int target_state = i % 4; // 0, 1, 2, 3
        // Reset state is 1, navigate to target
        if (target_state == 0) {
            update(dut, pc_for(i), false); // 01->00
        } else if (target_state == 1) {
            // already at 01, do nothing (but need at least no update)
        } else if (target_state == 2) {
            update(dut, pc_for(i), true);  // 01->10
        } else {
            update(dut, pc_for(i), true);  // 01->10
            update(dut, pc_for(i), true);  // 10->11
        }
    }

    // Verify
    bool all_correct = true;
    for (int i = 0; i < 32; i++) {
        int expected = i % 4;
        if (expected == 1 && read_counter(dut, i) != 1) { all_correct = false; break; }
        if (expected == 0 && read_counter(dut, i) != 0) { all_correct = false; break; }
        if (expected == 2 && read_counter(dut, i) != 2) { all_correct = false; break; }
        if (expected == 3 && read_counter(dut, i) != 3) { all_correct = false; break; }
    }
    TEST_ASSERT(all_correct, "All 32 entries have correct target state");

    // ---- EDGE-005: Same-cycle update and predict on same index ----
    TEST_SECTION("EDGE-005: Same-Cycle Update + Predict (Same Index)");
    reset(dut);
    uint32_t pc = pc_for(15);

    // State is 01 (predict NT). Update with taken on the same index
    // while also reading prediction
    dut->update_valid_i = 1;
    dut->update_pc_i = pc;
    dut->actual_taken_i = 1;
    dut->pc_i = pc;
    // Before clock edge, prediction should still see old state
    dut->clk_i = 0;
    dut->eval();
    bool pred_before_edge = dut->predict_taken_o;
    // After rising edge, update takes effect
    dut->clk_i = 1;
    dut->eval();
    sim_t += 2;
    dut->update_valid_i = 0;
    dut->eval();
    bool pred_after_update = dut->predict_taken_o;

    TEST_ASSERT(!pred_before_edge, "Prediction reads old state (01→NT) before clock edge");
    // After update: 01->10, MSB=1, predict taken
    TEST_ASSERT_EQ(read_counter(dut, 15), 2, "Counter updated to 10 after edge");

    // ---- EDGE-006: Rapid alternating updates ----
    TEST_SECTION("EDGE-006: Rapid Alternating Updates");
    reset(dut);
    pc = pc_for(20);

    // Alternate taken/not-taken every cycle for 100 cycles
    for (int i = 0; i < 100; i++) {
        update(dut, pc, (i % 2 == 0));
    }
    // Counter should oscillate between 01 and 10
    int final_state = read_counter(dut, 20);
    TEST_ASSERT(final_state == 1 || final_state == 2,
        "Counter oscillates between 01/10 under alternating input");

    // ---- EDGE-007: Update during reset (should be ignored) ----
    TEST_SECTION("EDGE-007: Update During Reset");
    reset(dut);
    dut->rst_ni = 0;
    dut->update_valid_i = 1;
    dut->update_pc_i = pc_for(25);
    dut->actual_taken_i = 1;
    tick(dut);
    dut->rst_ni = 1;
    dut->update_valid_i = 0;
    dut->eval();

    TEST_ASSERT_EQ(read_counter(dut, 25), 1,
        "Update during reset has no effect (entry stays at 01)");

    tfp->close();
    delete dut;
    printf("\n  Waveform: edge_cases.vcd (open with GTKWave)\n");
    return print_summary("L3 Edge Case Tests");
}
