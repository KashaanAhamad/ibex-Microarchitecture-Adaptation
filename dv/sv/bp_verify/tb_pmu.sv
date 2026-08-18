`timescale 1ns / 1ps

module tb_pmu;
  logic clk;
  logic rst_n;
  
  logic branch_set_i;
  logic branch_not_set_i;
  logic jump_set_i;
  logic instr_bp_taken_i;
  
  logic [31:0] branch_count_o;
  logic [31:0] branch_mispredict_count_o;
  logic [31:0] jump_count_o;
  logic [63:0] cycle_count_o;

  int pass_count = 0;
  int fail_count = 0;

  ibex_pmu dut (
    .clk(clk),
    .rst_n(rst_n),
    .branch_set_i(branch_set_i),
    .branch_not_set_i(branch_not_set_i),
    .jump_set_i(jump_set_i),
    .instr_bp_taken_i(instr_bp_taken_i),
    .branch_count_o(branch_count_o),
    .branch_mispredict_count_o(branch_mispredict_count_o),
    .jump_count_o(jump_count_o),
    .cycle_count_o(cycle_count_o)
  );

  // Clock generation
  initial clk = 0;
  always #5 clk = ~clk; // 100 MHz

  // Task for pass/fail checking (immediate)
  task automatic check(input logic [63:0] got, input logic [63:0] exp, input string msg);
    if (got !== exp) begin
      $error("[FAIL] %s: got=%0d, expected=%0d", msg, got, exp);
      fail_count++;
    end else begin
      $display("[PASS] %s", msg);
      pass_count++;
    end
  endtask

  task automatic reset_dut();
    rst_n = 0;
    branch_set_i = 0;
    branch_not_set_i = 0;
    jump_set_i = 0;
    instr_bp_taken_i = 0;
    repeat(2) @(posedge clk);
    rst_n = 1;
    @(posedge clk);
    #1;
  endtask

`ifndef IVERILOG_NO_COVERGROUP
  // Covergroup for functional coverage
  covergroup cg_pmu @(posedge clk);
    cp_branch_set: coverpoint branch_set_i;
    cp_branch_not_set: coverpoint branch_not_set_i;
    cp_jump_set: coverpoint jump_set_i;
    cp_bp_taken: coverpoint instr_bp_taken_i;
    
    cr_branch_mispredict: cross cp_branch_set, cp_bp_taken;
  endgroup

  cg_pmu cg_inst = new();
`endif

`ifndef IVERILOG_NO_SVA
  // SVA: Counters are monotonically non-decreasing post-reset
  property p_branch_count_monotonic;
    @(posedge clk) disable iff (!rst_n)
      branch_count_o >= $past(branch_count_o);
  endproperty
  assert property(p_branch_count_monotonic) else $error("SVA violation: branch_count_o decreased!");

  property p_mispredict_count_monotonic;
    @(posedge clk) disable iff (!rst_n)
      branch_mispredict_count_o >= $past(branch_mispredict_count_o);
  endproperty
  assert property(p_mispredict_count_monotonic) else $error("SVA violation: branch_mispredict_count_o decreased!");

  property p_jump_count_monotonic;
    @(posedge clk) disable iff (!rst_n)
      jump_count_o >= $past(jump_count_o);
  endproperty
  assert property(p_jump_count_monotonic) else $error("SVA violation: jump_count_o decreased!");
`endif

  // Main test sequence
  initial begin
    $display("Starting PMU SystemVerilog Tests...");
    $dumpfile("pmu_sv.vcd");
    $dumpvars(0, tb_pmu);

    // ---- PMU-001: Reset ----
    $display("--- PMU-001: Reset State ---");
    reset_dut();
    check(branch_count_o, 0, "branch_count = 0 after reset");
    check(branch_mispredict_count_o, 0, "mispredict_count = 0 after reset");
    check(jump_count_o, 0, "jump_count = 0 after reset");
    check(cycle_count_o, 0, "cycle_count = 0 after reset");

    // ---- PMU-002: Cycle Counter ----
    $display("--- PMU-002: Cycle Counter ---");
    reset_dut();
    @(posedge clk);
    #1;
    check(cycle_count_o, 1, "cycle_count = 1 after 1 tick");
    @(posedge clk);
    #1;
    check(cycle_count_o, 2, "cycle_count = 2 after 2 ticks");
    repeat(8) @(posedge clk);
    #1;
    check(cycle_count_o, 10, "cycle_count = 10 after 10 ticks");

    // ---- PMU-003: Branch Counting ----
    $display("--- PMU-003: Branch Counting ---");
    reset_dut();
    branch_set_i = 1; @(posedge clk); branch_set_i = 0; #1;
    check(branch_count_o, 1, "branch_count=1 after branch_set");

    branch_not_set_i = 1; @(posedge clk); branch_not_set_i = 0; #1;
    check(branch_count_o, 2, "branch_count=2 after branch_not_set");

    @(posedge clk);
    #1;
    check(branch_count_o, 2, "branch_count unchanged when no event");

    // ---- PMU-004: Mispredict Counting ----
    $display("--- PMU-004: Mispredict Detection ---");
    reset_dut();
    // Case 1: taken but predicted NT
    branch_set_i = 1; instr_bp_taken_i = 0; @(posedge clk);
    branch_set_i = 0; #1;
    check(branch_mispredict_count_o, 1, "mispredict: branch_set=1, bp_taken=0");

    // Case 2: taken and predicted taken
    branch_set_i = 1; instr_bp_taken_i = 1; @(posedge clk);
    branch_set_i = 0; instr_bp_taken_i = 0; #1;
    check(branch_mispredict_count_o, 1, "no mispredict: branch_set=1, bp_taken=1");

    // Case 3: NT but predicted taken
    branch_not_set_i = 1; instr_bp_taken_i = 1; @(posedge clk);
    branch_not_set_i = 0; instr_bp_taken_i = 0; #1;
    check(branch_mispredict_count_o, 2, "mispredict: bp_taken=1, branch_not_set=1");

    // Case 4: NT and predicted NT
    branch_not_set_i = 1; instr_bp_taken_i = 0; @(posedge clk);
    branch_not_set_i = 0; #1;
    check(branch_mispredict_count_o, 2, "no mispredict: branch_not_set=1, bp_taken=0");

    // ---- PMU-010: Jump Counting ----
    $display("--- PMU-010: Jump Counting ---");
    reset_dut();
    jump_set_i = 1; @(posedge clk); jump_set_i = 0; #1;
    check(jump_count_o, 1, "jump_count=1 after jump_set");
    jump_set_i = 1; @(posedge clk); jump_set_i = 0; #1;
    check(jump_count_o, 2, "jump_count=2 after second jump");
    @(posedge clk);
    #1;
    check(jump_count_o, 2, "jump_count unchanged when no jump");

    // ---- PMU-011: Counter Independence ----
    $display("--- PMU-011: Counter Independence ---");
    reset_dut();
    jump_set_i = 1; @(posedge clk); jump_set_i = 0; #1;
    check(branch_count_o, 0, "branch unaffected by jump");
    check(branch_mispredict_count_o, 0, "mispredict unaffected by jump");
    check(jump_count_o, 1, "jump incremented");

    // ---- PMU-012: High-Volume Counting ----
    $display("--- PMU-012: High-Volume Counting ---");
    reset_dut();
    branch_set_i = 1; instr_bp_taken_i = 0;
    repeat(1000) @(posedge clk);
    branch_set_i = 0; #1;
    check(branch_count_o, 1000, "1000 branches counted");
    check(branch_mispredict_count_o, 1000, "1000 mispredicts counted");

    $display("\n=== RESULTS: %0d passed, %0d failed ===", pass_count, fail_count);
    if (fail_count > 0) $fatal(1, "Test FAILED");
    $finish;
  end
endmodule
