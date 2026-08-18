// L1 Unit Tests for ibex_branch_predict (Static Branch Predictor)
// Tests: JAL, backward/forward branches, compressed, non-branch, is_branch/is_jump
#include "Vibex_branch_predict.h"
#include "verilated.h"
#include "test_common.h"

static uint64_t sim_t = 0;
static VerilatedVcdC* g_tfp = nullptr;

// Helper: set fetch_rdata and fetch_valid, evaluate combinationally
static void set_instr(Vibex_branch_predict* d, uint32_t instr, uint32_t pc) {
    d->fetch_rdata_i = instr;
    d->fetch_pc_i = pc;
    d->fetch_valid_i = 1;
    d->eval();
    if (g_tfp) {
        g_tfp->dump(sim_t);
        sim_t += 10;
    }
}

// RISC-V instruction encodings for testing
// JAL x0, 0                  → opcode 0x6F, offset=0
static const uint32_t INSTR_JAL_ZERO      = 0x0000006F;
// JAL x1, -4                 → backward JAL
static const uint32_t INSTR_JAL_BACKWARD  = 0xFFDFF0EF;
// BEQ x0, x0, -4             → backward branch (bit31=1)
// encoding: imm[12|10:5]=1111111, rs2=0, rs1=0, funct3=000, imm[4:1|11]=11101, opcode=1100011
static const uint32_t INSTR_BEQ_BACKWARD  = 0xFE000EE3;
// BEQ x0, x0, +8             → forward branch (bit31=0)
static const uint32_t INSTR_BEQ_FORWARD   = 0x00000463;
// NOP (ADDI x0, x0, 0)
static const uint32_t INSTR_NOP           = 0x00000013;
// LUI x1, 0x12345
static const uint32_t INSTR_LUI           = 0x123450B7;

// Compressed C.J (bits[15:13]=101, bits[1:0]=01) — always taken
static const uint32_t INSTR_CJ            = 0x0000A001;
// Compressed C.BEQZ with backward offset (bits[15:13]=110, bit[12]=1, bits[1:0]=01)
static const uint32_t INSTR_CBEQZ_BACK    = 0x0000D001;
// Compressed C.BEQZ with forward offset (bits[15:13]=110, bit[12]=0, bits[1:0]=01)
static const uint32_t INSTR_CBEQZ_FWD     = 0x0000C001;

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    auto* dut = new Vibex_branch_predict;
    VerilatedVcdC* tfp = new VerilatedVcdC;
    g_tfp = tfp;
    dut->trace(tfp, 99);
    tfp->open("branch_predict.vcd");

    dut->clk_i = 0;
    dut->rst_ni = 1;
    dut->fetch_valid_i = 0;
    dut->eval();
    if (g_tfp) {
        g_tfp->dump(sim_t);
        sim_t += 10;
    }

    // ---- BP-001: JAL always taken ----
    TEST_SECTION("BP-001: JAL Always Predicted Taken");
    set_instr(dut, INSTR_JAL_ZERO, 0x1000);
    TEST_ASSERT(dut->predict_branch_taken_o, "JAL x0,0 predicted taken");
    TEST_ASSERT(dut->predict_is_jump_o,      "JAL detected as jump");
    TEST_ASSERT(!dut->predict_is_branch_o,   "JAL not detected as branch");

    set_instr(dut, INSTR_JAL_BACKWARD, 0x2000);
    TEST_ASSERT(dut->predict_branch_taken_o, "Backward JAL predicted taken");

    // ---- BP-002: Backward branch predicted taken ----
    TEST_SECTION("BP-002: Backward Branch Predicted Taken");
    set_instr(dut, INSTR_BEQ_BACKWARD, 0x1000);
    TEST_ASSERT(dut->predict_branch_taken_o, "BEQ backward predicted taken");
    TEST_ASSERT(dut->predict_is_branch_o,    "BEQ detected as branch");
    TEST_ASSERT(!dut->predict_is_jump_o,     "BEQ not detected as jump");

    // ---- BP-003: Forward branch predicted not-taken ----
    TEST_SECTION("BP-003: Forward Branch Not Predicted Taken");
    set_instr(dut, INSTR_BEQ_FORWARD, 0x1000);
    TEST_ASSERT(!dut->predict_branch_taken_o, "BEQ forward not predicted taken");
    TEST_ASSERT(dut->predict_is_branch_o,     "BEQ forward detected as branch");

    // ---- BP-004: Non-branch/jump instruction ----
    TEST_SECTION("BP-004: Non-Branch Instruction");
    set_instr(dut, INSTR_NOP, 0x1000);
    TEST_ASSERT(!dut->predict_branch_taken_o, "NOP not predicted taken");
    TEST_ASSERT(!dut->predict_is_branch_o,    "NOP not a branch");
    TEST_ASSERT(!dut->predict_is_jump_o,      "NOP not a jump");

    set_instr(dut, INSTR_LUI, 0x1000);
    TEST_ASSERT(!dut->predict_branch_taken_o, "LUI not predicted taken");

    // ---- BP-005: Compressed jump C.J ----
    TEST_SECTION("BP-005: Compressed Jump (C.J)");
    set_instr(dut, INSTR_CJ, 0x1000);
    TEST_ASSERT(dut->predict_branch_taken_o, "C.J predicted taken");
    TEST_ASSERT(dut->predict_is_jump_o,      "C.J detected as jump");
    TEST_ASSERT(!dut->predict_is_branch_o,   "C.J not a branch");

    // ---- BP-006: Compressed backward branch ----
    TEST_SECTION("BP-006: Compressed Backward Branch");
    set_instr(dut, INSTR_CBEQZ_BACK, 0x1000);
    TEST_ASSERT(dut->predict_branch_taken_o, "C.BEQZ backward predicted taken");
    TEST_ASSERT(dut->predict_is_branch_o,    "C.BEQZ detected as branch");

    // ---- BP-007: Compressed forward branch ----
    TEST_SECTION("BP-007: Compressed Forward Branch");
    set_instr(dut, INSTR_CBEQZ_FWD, 0x1000);
    TEST_ASSERT(!dut->predict_branch_taken_o, "C.BEQZ forward not predicted taken");

    // ---- BP-008: fetch_valid=0 suppresses prediction ----
    TEST_SECTION("BP-008: Fetch Valid Gating");
    dut->fetch_rdata_i = INSTR_JAL_ZERO;
    dut->fetch_pc_i = 0x1000;
    dut->fetch_valid_i = 0;
    dut->eval();
    if (g_tfp) {
        g_tfp->dump(sim_t);
        sim_t += 10;
    }
    TEST_ASSERT(!dut->predict_branch_taken_o, "No prediction when fetch_valid=0");

    // ---- BP-009: Target PC calculation ----
    TEST_SECTION("BP-009: Branch Target PC");
    set_instr(dut, INSTR_BEQ_FORWARD, 0x1000);
    // BEQ x0,x0,+8: target should be PC + 8 = 0x1008
    TEST_ASSERT_EQ(dut->predict_branch_pc_o, 0x1008, "BEQ +8 target = PC+8");

    tfp->close();
    delete dut;
    printf("\n  Waveform: branch_predict.vcd (open with GTKWave)\n");
    return print_summary("L1 Branch Predict Unit Tests");
}
