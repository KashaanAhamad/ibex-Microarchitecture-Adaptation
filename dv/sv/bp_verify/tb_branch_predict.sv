`timescale 1ns / 1ps

module tb_branch_predict;
  logic clk_i;
  logic rst_ni;

  logic [31:0] fetch_rdata_i;
  logic [31:0] fetch_pc_i;
  logic        fetch_valid_i;

  logic        predict_branch_taken_o;
  logic [31:0] predict_branch_pc_o;
  logic        predict_is_branch_o;
  logic        predict_is_jump_o;

  int pass_count = 0;
  int fail_count = 0;

  ibex_branch_predict dut (
    .clk_i(clk_i),
    .rst_ni(rst_ni),
    .fetch_rdata_i(fetch_rdata_i),
    .fetch_pc_i(fetch_pc_i),
    .fetch_valid_i(fetch_valid_i),
    .predict_branch_taken_o(predict_branch_taken_o),
    .predict_branch_pc_o(predict_branch_pc_o),
    .predict_is_branch_o(predict_is_branch_o),
    .predict_is_jump_o(predict_is_jump_o)
  );

  // Clock generation
  initial clk_i = 0;
  always #5 clk_i = ~clk_i; // 100 MHz

  // Task for pass/fail checking (immediate)
  task automatic check(input logic [31:0] got, input logic [31:0] exp, input string msg);
    if (got !== exp) begin
      $error("[FAIL] %s: got=0x%0x, expected=0x%0x", msg, got, exp);
      fail_count++;
    end else begin
      $display("[PASS] %s", msg);
      pass_count++;
    end
  endtask

  // Instruction encodings
  localparam logic [31:0] INSTR_JAL_ZERO     = 32'h0000006F;
  localparam logic [31:0] INSTR_JAL_BACKWARD = 32'hFFDFF0EF;
  localparam logic [31:0] INSTR_BEQ_BACKWARD = 32'hFE000EE3;
  localparam logic [31:0] INSTR_BEQ_FORWARD  = 32'h00000463;
  localparam logic [31:0] INSTR_NOP          = 32'h00000013;
  localparam logic [31:0] INSTR_LUI          = 32'h123450B7;
  localparam logic [31:0] INSTR_CJ           = 32'h0000A001;
  localparam logic [31:0] INSTR_CBEQZ_BACK   = 32'h0000D001;
  localparam logic [31:0] INSTR_CBEQZ_FWD    = 32'h0000C001;

  task automatic set_instr(input logic [31:0] instr, input logic [31:0] pc);
    fetch_rdata_i = instr;
    fetch_pc_i = pc;
    fetch_valid_i = 1'b1;
    #1; // allow combinational logic to settle
  endtask

`ifndef IVERILOG_NO_COVERGROUP
  // Covergroup for functional coverage
  covergroup cg_branch_predict @(posedge clk_i);
    cp_valid: coverpoint fetch_valid_i;
    cp_predict_taken: coverpoint predict_branch_taken_o;
    cp_is_branch: coverpoint predict_is_branch_o;
    cp_is_jump: coverpoint predict_is_jump_o;
    
    cr_valid_taken: cross cp_valid, cp_predict_taken {
      ignore_bins ignore_invalid = binsof(cp_valid) intersect {0};
    }
    cr_branch_jump: cross cp_is_branch, cp_is_jump {
      ignore_bins invalid_both = binsof(cp_is_branch) intersect {1} && binsof(cp_is_jump) intersect {1}; // Both can't be 1
    }
  endgroup

  cg_branch_predict cg_inst = new();
`endif

`ifndef IVERILOG_NO_SVA
  // SVA bounds check
  property p_onehot_instr;
    @(posedge clk_i) disable iff (!rst_ni)
      fetch_valid_i |-> $onehot0({predict_is_jump_o, predict_is_branch_o});
  endproperty
  assert property(p_onehot_instr) else $error("SVA violation: Branch predict outputs not onehot0!");

  property p_no_taken_without_valid;
    @(posedge clk_i) disable iff (!rst_ni)
      predict_branch_taken_o |-> fetch_valid_i;
  endproperty
  assert property(p_no_taken_without_valid) else $error("SVA violation: Taken prediction without valid fetch!");
`endif

  // Main test sequence
  initial begin
    $display("Starting Branch Predictor SystemVerilog Tests...");
    $dumpfile("branch_predict_sv.vcd");
    $dumpvars(0, tb_branch_predict);
    
    rst_ni = 0;
    fetch_valid_i = 0;
    fetch_rdata_i = 0;
    fetch_pc_i = 0;
    #20;
    rst_ni = 1;

    // ---- BP-001: JAL Always Taken ----
    $display("--- BP-001: JAL Always Predicted Taken ---");
    set_instr(INSTR_JAL_ZERO, 32'h1000);
    check(predict_branch_taken_o, 1'b1, "JAL x0,0 predicted taken");
    check(predict_is_jump_o, 1'b1, "JAL detected as jump");
    check(predict_is_branch_o, 1'b0, "JAL not detected as branch");

    set_instr(INSTR_JAL_BACKWARD, 32'h2000);
    check(predict_branch_taken_o, 1'b1, "Backward JAL predicted taken");

    // ---- BP-002: Backward Branch ----
    $display("--- BP-002: Backward Branch Predicted Taken ---");
    set_instr(INSTR_BEQ_BACKWARD, 32'h1000);
    check(predict_branch_taken_o, 1'b1, "BEQ backward predicted taken");
    check(predict_is_branch_o, 1'b1, "BEQ detected as branch");
    check(predict_is_jump_o, 1'b0, "BEQ not detected as jump");

    // ---- BP-003: Forward Branch ----
    $display("--- BP-003: Forward Branch Not Predicted Taken ---");
    set_instr(INSTR_BEQ_FORWARD, 32'h1000);
    check(predict_branch_taken_o, 1'b0, "BEQ forward not predicted taken");
    check(predict_is_branch_o, 1'b1, "BEQ forward detected as branch");

    // ---- BP-004: Non-Branch Instruction ----
    $display("--- BP-004: Non-Branch Instruction ---");
    set_instr(INSTR_NOP, 32'h1000);
    check(predict_branch_taken_o, 1'b0, "NOP not predicted taken");
    check(predict_is_branch_o, 1'b0, "NOP not a branch");
    check(predict_is_jump_o, 1'b0, "NOP not a jump");

    set_instr(INSTR_LUI, 32'h1000);
    check(predict_branch_taken_o, 1'b0, "LUI not predicted taken");

    // ---- BP-005: Compressed Jump ----
    $display("--- BP-005: Compressed Jump (C.J) ---");
    set_instr(INSTR_CJ, 32'h1000);
    check(predict_branch_taken_o, 1'b1, "C.J predicted taken");
    check(predict_is_jump_o, 1'b1, "C.J detected as jump");
    check(predict_is_branch_o, 1'b0, "C.J not a branch");

    // ---- BP-006: Compressed Backward Branch ----
    $display("--- BP-006: Compressed Backward Branch ---");
    set_instr(INSTR_CBEQZ_BACK, 32'h1000);
    check(predict_branch_taken_o, 1'b1, "C.BEQZ backward predicted taken");
    check(predict_is_branch_o, 1'b1, "C.BEQZ detected as branch");

    // ---- BP-007: Compressed Forward Branch ----
    $display("--- BP-007: Compressed Forward Branch ---");
    set_instr(INSTR_CBEQZ_FWD, 32'h1000);
    check(predict_branch_taken_o, 1'b0, "C.BEQZ forward not predicted taken");

    // ---- BP-008: Fetch Valid Gating ----
    $display("--- BP-008: Fetch Valid Gating ---");
    fetch_valid_i = 1'b0;
    #1;
    check(predict_branch_taken_o, 1'b0, "No prediction when fetch_valid=0");

    // ---- BP-009: Branch Target PC ----
    $display("--- BP-009: Branch Target PC ---");
    set_instr(INSTR_BEQ_FORWARD, 32'h1000);
    check(predict_branch_pc_o, 32'h1008, "BEQ +8 target = PC+8");

    // Let the last instruction settle
    #20;

    $display("\n=== RESULTS: %0d passed, %0d failed ===", pass_count, fail_count);
    if (fail_count > 0) $fatal(1, "Test FAILED");
    $finish;
  end
endmodule
