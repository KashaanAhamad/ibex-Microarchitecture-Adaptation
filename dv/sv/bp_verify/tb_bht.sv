`timescale 1ns / 1ps

module tb_bht;
  parameter int BHT_ENTRIES = 32;
  parameter int INDEX_BITS  = 5;

  logic         clk_i;
  logic         rst_ni;

  logic [31:0]  pc_i;
  logic         predict_taken_o;

  logic         update_valid_i;
  logic [31:0]  update_pc_i;
  logic         actual_taken_i;

  int pass_count = 0;
  int fail_count = 0;

  ibex_bht #(
    .BHT_ENTRIES(BHT_ENTRIES),
    .INDEX_BITS(INDEX_BITS)
  ) dut (
    .clk_i(clk_i),
    .rst_ni(rst_ni),
    .pc_i(pc_i),
    .predict_taken_o(predict_taken_o),
    .update_valid_i(update_valid_i),
    .update_pc_i(update_pc_i),
    .actual_taken_i(actual_taken_i)
  );

  // Clock generation
  initial clk_i = 0;
  always #5 clk_i = ~clk_i; // 100 MHz



  // Task for pass/fail checking (immediate)
  task automatic check(input logic got, input logic exp, input string msg);
    if (got !== exp) begin
      $error("[FAIL] %s: got=%0b, expected=%0b", msg, got, exp);
      fail_count++;
    end else begin
      $display("[PASS] %s", msg);
      pass_count++;
    end
  endtask

  // Helper tasks
  task automatic reset_dut();
    rst_ni = 0;
    update_valid_i = 0;
    pc_i = 0;
    update_pc_i = 0;
    actual_taken_i = 0;
    repeat(2) @(posedge clk_i);
    rst_ni = 1;
    #1;
  endtask

  function automatic logic [31:0] pc_for_index(int idx);
    return idx << 2;
  endfunction

  task automatic update(input logic [31:0] pc, input logic taken);
    @(posedge clk_i);
    update_valid_i <= 1'b1;
    update_pc_i <= pc;
    actual_taken_i <= taken;
    @(posedge clk_i);
    update_valid_i <= 1'b0;
    #1;
  endtask

  task automatic predict(input logic [31:0] pc, output logic taken);
    @(posedge clk_i);
    pc_i <= pc;
    @(posedge clk_i);
    #1;
    taken = predict_taken_o;
  endtask

  function automatic int read_counter(int idx);
    return dut.bht[idx];
  endfunction

`ifndef IVERILOG_NO_COVERGROUP
  // Covergroup for functional coverage
  // Guarded by IVERILOG_NO_COVERGROUP as iverilog support for covergroups is limited
  covergroup cg_bht @(posedge clk_i);
    cp_update_valid: coverpoint update_valid_i;
    cp_actual_taken: coverpoint actual_taken_i {
      bins taken = {1};
      bins not_taken = {0};
    }
    cp_bht_state: coverpoint dut.bht[update_pc_i[INDEX_BITS+1:2]] {
      bins strongly_not_taken = {2'b00};
      bins weakly_not_taken   = {2'b01};
      bins weakly_taken       = {2'b10};
      bins strongly_taken     = {2'b11};
    }
    cr_update_state: cross cp_update_valid, cp_actual_taken, cp_bht_state {
      ignore_bins ignore_invalid = binsof(cp_update_valid) intersect {0};
    }
  endgroup

  cg_bht cg_inst = new();
`endif

`ifndef IVERILOG_NO_SVA
  // SVA bounds check
  genvar i;
  generate
    for (i = 0; i < BHT_ENTRIES; i++) begin : gen_sva_bounds
      property p_counter_bounds;
        @(posedge clk_i) disable iff (!rst_ni)
          dut.bht[i] inside {2'b00, 2'b01, 2'b10, 2'b11};
      endproperty
      assert property(p_counter_bounds) else $error("SVA violation: BHT counter %0d out of bounds!", i);
    end
  endgenerate
`endif

  // Main test sequence
  initial begin
    logic pred_val;
    logic all_wnt;
    logic [31:0] pc_a, pc_b, pc;

    $display("Starting BHT SystemVerilog Tests...");
    $dumpfile("bht_sv.vcd");
    $dumpvars(0, tb_bht);

    // ---- BHT-001: Reset State ----
    $display("--- BHT-001: Reset State ---");
    reset_dut();
    all_wnt = 1'b1;
    for (int j = 0; j < BHT_ENTRIES; j++) begin
      if (read_counter(j) !== 2'b01) all_wnt = 1'b0;
    end
    check(all_wnt, 1'b1, "All entries = 01 after reset");

    pc_i = pc_for_index(0); #1;
    check(predict_taken_o, 1'b0, "Prediction is NT after reset (index 0)");

    // ---- BHT-002: 2-bit FSM All Transitions ----
    $display("--- BHT-002: 2-bit Saturating Counter FSM ---");
    reset_dut();
    pc = pc_for_index(5);
    check(read_counter(5), 2'b01, "Initial state = 01");
    
    update(pc, 1'b0); // 01 -> 00
    check(read_counter(5), 2'b00, "01 + NT -> 00");
    
    update(pc, 1'b0); // 00 -> 00
    check(read_counter(5), 2'b00, "00 + NT -> 00 (saturate)");
    
    update(pc, 1'b1); // 00 -> 01
    check(read_counter(5), 2'b01, "00 + T -> 01");
    
    update(pc, 1'b1); // 01 -> 10
    check(read_counter(5), 2'b10, "01 + T -> 10");
    
    update(pc, 1'b1); // 10 -> 11
    check(read_counter(5), 2'b11, "10 + T -> 11");
    
    update(pc, 1'b1); // 11 -> 11
    check(read_counter(5), 2'b11, "11 + T -> 11 (saturate)");
    
    update(pc, 1'b0); // 11 -> 10
    check(read_counter(5), 2'b10, "11 + NT -> 10");
    
    update(pc, 1'b0); // 10 -> 01
    check(read_counter(5), 2'b01, "10 + NT -> 01");

    // ---- BHT-003: MSB-based Prediction ----
    $display("--- BHT-003: MSB-based Prediction ---");
    reset_dut();
    pc = pc_for_index(10);
    pc_i = pc; #1; check(predict_taken_o, 1'b0, "State 01: predict NT");
    update(pc, 1'b1); // 10
    pc_i = pc; #1; check(predict_taken_o, 1'b1, "State 10: predict T");
    update(pc, 1'b1); // 11
    pc_i = pc; #1; check(predict_taken_o, 1'b1, "State 11: predict T");
    update(pc, 1'b0); // 10
    pc_i = pc; #1; check(predict_taken_o, 1'b1, "State 10: predict T");
    update(pc, 1'b0); // 01
    pc_i = pc; #1; check(predict_taken_o, 1'b0, "State 01: predict NT");
    update(pc, 1'b0); // 00
    pc_i = pc; #1; check(predict_taken_o, 1'b0, "State 00: predict NT");

    // ---- BHT-004: PC-to-Index Mapping ----
    $display("--- BHT-004: PC-to-Index Mapping ---");
    reset_dut();
    pc_a = pc_for_index(7);
    pc_b = pc_a + (32 << 2);
    update(pc_a, 1'b1);
    update(pc_a, 1'b1); // entry 7 is now 11
    pc_i = pc_b; #1; check(predict_taken_o, 1'b1, "Aliased PCs share same entry");

    // ---- BHT-005: Multi-Entry Independence ----
    $display("--- BHT-005: Multi-Entry Independence ---");
    reset_dut();
    update(pc_for_index(0), 1'b1); update(pc_for_index(0), 1'b1); update(pc_for_index(0), 1'b1);
    update(pc_for_index(1), 1'b0); update(pc_for_index(1), 1'b0);
    pc_i = pc_for_index(0); #1; check(predict_taken_o, 1'b1, "Entry 0 trained T");
    pc_i = pc_for_index(1); #1; check(predict_taken_o, 1'b0, "Entry 1 trained NT");
    pc_i = pc_for_index(2); #1; check(predict_taken_o, 1'b0, "Entry 2 still NT");

    // ---- BHT-006: Update-Valid Gating ----
    $display("--- BHT-006: Update-Valid Gating ---");
    reset_dut();
    pc = pc_for_index(20);
    update_valid_i <= 1'b0;
    update_pc_i <= pc;
    actual_taken_i <= 1'b1;
    @(posedge clk_i);
    #1;
    check(read_counter(20), 2'b01, "No update when valid=0");

    // ---- BHT-007: Reset Mid-Operation ----
    $display("--- BHT-007: Reset Mid-Operation ---");
    reset_dut();
    for(int k=0; k<5; k++) update(pc_for_index(5), 1'b1);
    check(read_counter(5), 2'b11, "Entry 5 strongly T before reset");
    rst_ni = 0; @(posedge clk_i); rst_ni = 1;
    #1;
    check(read_counter(5), 2'b01, "Entry 5 returns to 01 after reset");

    // ---- BHT-008: Saturation Hold ----
    $display("--- BHT-008: Saturation Hold ---");
    reset_dut();
    for(int k=0; k<10; k++) update(pc_for_index(0), 1'b1);
    check(read_counter(0), 2'b11, "Saturated at 11");
    for(int k=0; k<50; k++) update(pc_for_index(0), 1'b1);
    check(read_counter(0), 2'b11, "Still 11 after 50 more T");

    // ---- BHT-009: Rapid Alternating Updates ----
    $display("--- BHT-009: Rapid Alternating Updates ---");
    reset_dut();
    pc = pc_for_index(20);
    for(int k=0; k<100; k++) update(pc, (k%2==0));
    check((read_counter(20) == 2'b01 || read_counter(20) == 2'b10), 1'b1, "Counter oscillates between 01/10");

    // ---- BHT-010: Update During Reset ----
    $display("--- BHT-010: Update During Reset ---");
    reset_dut();
    rst_ni = 0;
    update_valid_i = 1'b1;
    update_pc_i = pc_for_index(25);
    actual_taken_i = 1'b1;
    @(posedge clk_i);
    update_valid_i = 1'b0;
    @(posedge clk_i);
    rst_ni = 1;
    #1;
    check(read_counter(25), 2'b01, "Update during reset ignored");

    $display("\n=== RESULTS: %0d passed, %0d failed ===", pass_count, fail_count);
    if (fail_count > 0) $fatal(1, "Test FAILED");
    $finish;
  end
endmodule
