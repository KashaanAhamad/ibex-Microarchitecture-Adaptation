// L1 Unit Tests for ibex_pmu (Performance Monitoring Unit)
// Tests: reset, cycle counter, branch count, mispredict count, jump count
#include "Vibex_pmu.h"
#include "verilated.h"
#include "test_common.h"

static uint64_t sim_t = 0;
static VerilatedVcdC* tfp = nullptr;

static void tick(Vibex_pmu* d) {
    d->clk = 0; d->eval(); if (tfp) tfp->dump(sim_t); sim_t++;
    d->clk = 1; d->eval(); if (tfp) tfp->dump(sim_t); sim_t++;
}

static void reset(Vibex_pmu* d) {
    d->rst_n = 0;
    d->branch_set_i = 0;
    d->branch_not_set_i = 0;
    d->jump_set_i = 0;
    d->instr_bp_taken_i = 0;
    tick(d); tick(d);
    d->rst_n = 1;
    d->eval();
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    auto* dut = new Vibex_pmu;
    tfp = new VerilatedVcdC;
    dut->trace(tfp, 99);
    tfp->open("pmu.vcd");

    // ---- PMU-001: Reset ----
    TEST_SECTION("PMU-001: Reset State");
    reset(dut);
    TEST_ASSERT_EQ(dut->branch_count_o, 0, "branch_count = 0 after reset");
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 0, "mispredict_count = 0 after reset");
    TEST_ASSERT_EQ(dut->jump_count_o, 0, "jump_count = 0 after reset");
    TEST_ASSERT_EQ(dut->cycle_count_o, 0, "cycle_count = 0 after reset");

    // ---- PMU-002: Cycle counter ----
    TEST_SECTION("PMU-002: Cycle Counter");
    reset(dut);
    tick(dut);
    TEST_ASSERT_EQ(dut->cycle_count_o, 1, "cycle_count = 1 after 1 tick");
    tick(dut);
    TEST_ASSERT_EQ(dut->cycle_count_o, 2, "cycle_count = 2 after 2 ticks");
    for (int i = 0; i < 8; i++) tick(dut);
    TEST_ASSERT_EQ(dut->cycle_count_o, 10, "cycle_count = 10 after 10 ticks");

    // ---- PMU-003: Branch counting ----
    TEST_SECTION("PMU-003: Branch Counting");
    reset(dut);

    // branch_set_i triggers branch_event
    dut->branch_set_i = 1;
    tick(dut);
    dut->branch_set_i = 0;
    TEST_ASSERT_EQ(dut->branch_count_o, 1, "branch_count=1 after branch_set");

    // branch_not_set_i also triggers branch_event
    dut->branch_not_set_i = 1;
    tick(dut);
    dut->branch_not_set_i = 0;
    TEST_ASSERT_EQ(dut->branch_count_o, 2, "branch_count=2 after branch_not_set");

    // No event → no increment
    tick(dut);
    TEST_ASSERT_EQ(dut->branch_count_o, 2, "branch_count unchanged when no branch event");

    // ---- PMU-004: Mispredict counting ----
    TEST_SECTION("PMU-004: Mispredict Detection");
    reset(dut);

    // Case 1: branch_set && !bp_taken → mispredict (branch taken but predicted not-taken)
    dut->branch_set_i = 1;
    dut->instr_bp_taken_i = 0;
    tick(dut);
    dut->branch_set_i = 0;
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 1,
        "mispredict: branch_set=1, bp_taken=0");

    // Case 2: branch_set && bp_taken → correct (no mispredict)
    dut->branch_set_i = 1;
    dut->instr_bp_taken_i = 1;
    tick(dut);
    dut->branch_set_i = 0;
    dut->instr_bp_taken_i = 0;
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 1,
        "no mispredict: branch_set=1, bp_taken=1");

    // Case 3: bp_taken && branch_not_set → mispredict (predicted taken but not taken)
    dut->branch_not_set_i = 1;
    dut->instr_bp_taken_i = 1;
    tick(dut);
    dut->branch_not_set_i = 0;
    dut->instr_bp_taken_i = 0;
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 2,
        "mispredict: bp_taken=1, branch_not_set=1");

    // Case 4: branch_not_set && !bp_taken → correct (both say not taken)
    dut->branch_not_set_i = 1;
    dut->instr_bp_taken_i = 0;
    tick(dut);
    dut->branch_not_set_i = 0;
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 2,
        "no mispredict: branch_not_set=1, bp_taken=0");

    // ---- PMU-005: Jump counting ----
    TEST_SECTION("PMU-005: Jump Counting");
    reset(dut);

    dut->jump_set_i = 1;
    tick(dut);
    dut->jump_set_i = 0;
    TEST_ASSERT_EQ(dut->jump_count_o, 1, "jump_count=1 after jump_set");

    dut->jump_set_i = 1;
    tick(dut);
    dut->jump_set_i = 0;
    TEST_ASSERT_EQ(dut->jump_count_o, 2, "jump_count=2 after second jump");

    tick(dut);
    TEST_ASSERT_EQ(dut->jump_count_o, 2, "jump_count unchanged when no jump");

    // ---- PMU-006: Counter independence ----
    TEST_SECTION("PMU-006: Counter Independence");
    reset(dut);

    // Only trigger jump — branch and mispredict should stay 0
    dut->jump_set_i = 1;
    tick(dut);
    dut->jump_set_i = 0;
    TEST_ASSERT_EQ(dut->branch_count_o, 0, "branch unaffected by jump");
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 0, "mispredict unaffected by jump");
    TEST_ASSERT_EQ(dut->jump_count_o, 1, "jump incremented");

    // ---- PMU-007: Counter near overflow (edge case) ----
    TEST_SECTION("PMU-007: Counter Behavior Over Many Cycles");
    reset(dut);
    for (int i = 0; i < 1000; i++) {
        dut->branch_set_i = 1;
        dut->instr_bp_taken_i = 0; // mispredict every time
        tick(dut);
    }
    dut->branch_set_i = 0;
    TEST_ASSERT_EQ(dut->branch_count_o, 1000, "1000 branches counted");
    TEST_ASSERT_EQ(dut->branch_mispredict_count_o, 1000, "1000 mispredicts counted");

    tfp->close();
    delete dut;
    printf("\n  Waveform: pmu.vcd (open with GTKWave)\n");
    return print_summary("L1 PMU Unit Tests");
}
