// L1 Unit Tests for ibex_bht (Branch History Table)
// Tests: reset state, 2-bit FSM transitions, prediction, indexing, independence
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

// PC whose BHT index = idx  (index = pc[6:2] for 32 entries)
static uint32_t pc_for_index(int idx) {
    return (uint32_t)(idx << 2);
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

// Read internal BHT counter via public flat access
static int read_counter(Vibex_bht* d, int idx) {
    return d->rootp->ibex_bht__DOT__bht[idx];
}

// =========================================================
int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    auto* dut = new Vibex_bht;
    tfp = new VerilatedVcdC;
    dut->trace(tfp, 99);
    tfp->open("bht.vcd");

    // ---- BHT-001: Reset test ----
    TEST_SECTION("BHT-001: Reset State");
    reset(dut);
    bool all_wnt = true;
    for (int i = 0; i < 32; i++) {
        if (read_counter(dut, i) != 1) { all_wnt = false; break; }
    }
    TEST_ASSERT(all_wnt, "All entries = 01 (weakly not-taken) after reset");
    TEST_ASSERT(!predict(dut, pc_for_index(0)), "Prediction is not-taken after reset (index 0)");
    TEST_ASSERT(!predict(dut, pc_for_index(15)), "Prediction is not-taken after reset (index 15)");
    TEST_ASSERT(!predict(dut, pc_for_index(31)), "Prediction is not-taken after reset (index 31)");

    // ---- BHT-002: Full 2-bit counter FSM ----
    TEST_SECTION("BHT-002: 2-bit Saturating Counter FSM");
    reset(dut);
    uint32_t pc = pc_for_index(5);

    // After reset: state = 01
    TEST_ASSERT_EQ(read_counter(dut, 5), 1, "Initial state = 01");

    // 01 -> not-taken -> 00
    update(dut, pc, false);
    TEST_ASSERT_EQ(read_counter(dut, 5), 0, "01 + NT -> 00");

    // 00 -> not-taken -> 00 (saturate low)
    update(dut, pc, false);
    TEST_ASSERT_EQ(read_counter(dut, 5), 0, "00 + NT -> 00 (saturate)");

    // 00 -> taken -> 01
    update(dut, pc, true);
    TEST_ASSERT_EQ(read_counter(dut, 5), 1, "00 + T -> 01");

    // 01 -> taken -> 10
    update(dut, pc, true);
    TEST_ASSERT_EQ(read_counter(dut, 5), 2, "01 + T -> 10");

    // 10 -> taken -> 11
    update(dut, pc, true);
    TEST_ASSERT_EQ(read_counter(dut, 5), 3, "10 + T -> 11");

    // 11 -> taken -> 11 (saturate high)
    update(dut, pc, true);
    TEST_ASSERT_EQ(read_counter(dut, 5), 3, "11 + T -> 11 (saturate)");

    // 11 -> not-taken -> 10
    update(dut, pc, false);
    TEST_ASSERT_EQ(read_counter(dut, 5), 2, "11 + NT -> 10");

    // 10 -> not-taken -> 01
    update(dut, pc, false);
    TEST_ASSERT_EQ(read_counter(dut, 5), 1, "10 + NT -> 01");

    // ---- BHT-003: MSB-based prediction ----
    TEST_SECTION("BHT-003: Prediction Correctness");
    reset(dut);
    pc = pc_for_index(10);

    // State 01 -> MSB=0 -> predict not-taken
    TEST_ASSERT(!predict(dut, pc), "State 01: predict not-taken");

    // Move to 10
    update(dut, pc, true); // 01->10
    TEST_ASSERT(predict(dut, pc), "State 10: predict taken");

    // Move to 11
    update(dut, pc, true); // 10->11
    TEST_ASSERT(predict(dut, pc), "State 11: predict taken");

    // Move to 10
    update(dut, pc, false); // 11->10
    TEST_ASSERT(predict(dut, pc), "State 10: still predict taken");

    // Move to 01
    update(dut, pc, false); // 10->01
    TEST_ASSERT(!predict(dut, pc), "State 01: predict not-taken");

    // Move to 00
    update(dut, pc, false); // 01->00
    TEST_ASSERT(!predict(dut, pc), "State 00: predict not-taken");

    // ---- BHT-004: Index mapping ----
    TEST_SECTION("BHT-004: PC-to-Index Mapping");
    reset(dut);

    // pc[6:2] extracts the index; verify two PCs with same index alias
    uint32_t pc_a = pc_for_index(7);           // index 7
    uint32_t pc_b = pc_a + (32 << 2);          // same index (wraps)

    update(dut, pc_a, true);  // 01->10
    update(dut, pc_a, true);  // 10->11
    // pc_b maps to same index, should see state 11
    TEST_ASSERT(predict(dut, pc_b), "Aliased PCs share the same BHT entry");

    // Different index should be unaffected
    TEST_ASSERT(!predict(dut, pc_for_index(8)), "Different index unaffected (still 01)");

    // ---- BHT-005: Multi-entry independence ----
    TEST_SECTION("BHT-005: Multi-Entry Independence");
    reset(dut);

    // Train entry 0 to strongly-taken
    for (int i = 0; i < 3; i++) update(dut, pc_for_index(0), true);
    // Train entry 1 to strongly-not-taken
    for (int i = 0; i < 2; i++) update(dut, pc_for_index(1), false);

    TEST_ASSERT(predict(dut, pc_for_index(0)),  "Entry 0 trained taken");
    TEST_ASSERT(!predict(dut, pc_for_index(1)), "Entry 1 trained not-taken");
    TEST_ASSERT(!predict(dut, pc_for_index(2)), "Entry 2 still at reset (not-taken)");

    // ---- BHT-006: No update when update_valid_i is low ----
    TEST_SECTION("BHT-006: Update Valid Gating");
    reset(dut);
    pc = pc_for_index(20);

    dut->update_valid_i = 0;
    dut->update_pc_i = pc;
    dut->actual_taken_i = 1;
    tick(dut);
    TEST_ASSERT_EQ(read_counter(dut, 20), 1, "No update when update_valid_i=0");

    tfp->close();
    delete dut;
    printf("\n  Waveform: bht.vcd (open with GTKWave)\n");
    return print_summary("L1 BHT Unit Tests");
}
