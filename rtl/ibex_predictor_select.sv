// Copyright lowRISC contributors (modifications).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

/**
 * Adaptive Branch Predictor Selector
 *
 * Tournament-style selector between BHT and static branch predictor.
 * Uses a saturating counter that increments when BHT is correct and static
 * is wrong, and decrements in the opposite case. When both agree, no update
 * occurs (no information gained).
 *
 * Counter > THRESHOLD  → select BHT
 * Counter <= THRESHOLD → select static
 *
 * Starts biased slightly towards static predictor to handle BHT cold-start.
 */

module ibex_predictor_select #(
  parameter int unsigned COUNTER_WIDTH = 4,
  parameter int unsigned THRESHOLD     = (2**COUNTER_WIDTH) / 2  // midpoint = 8
) (
  input  logic clk_i,
  input  logic rst_ni,

  // From branch resolution (ID/EX stage)
  input  logic update_valid_i,        // a conditional branch just resolved
  input  logic bht_was_correct_i,     // BHT prediction matched actual outcome
  input  logic static_was_correct_i,  // static prediction matched actual outcome

  // Output: which predictor to use for next fetch
  output logic select_bht_o           // 1 = use BHT, 0 = use static
);

  localparam int unsigned MAX_COUNT = (2**COUNTER_WIDTH) - 1;
  // Start slightly biased to static (THRESHOLD - 1) so BHT must prove itself
  localparam int unsigned RESET_VAL = THRESHOLD - 1;

  logic [COUNTER_WIDTH-1:0] confidence_counter;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      confidence_counter <= RESET_VAL[COUNTER_WIDTH-1:0];
    end else if (update_valid_i) begin
      if (bht_was_correct_i & ~static_was_correct_i) begin
        // BHT right, static wrong → favor BHT more
        if (confidence_counter < MAX_COUNT[COUNTER_WIDTH-1:0])
          confidence_counter <= confidence_counter + 1;
      end else if (~bht_was_correct_i & static_was_correct_i) begin
        // Static right, BHT wrong → favor static more
        if (confidence_counter > 0)
          confidence_counter <= confidence_counter - 1;
      end
      // Both correct or both wrong → no information, no update
    end
  end

  assign select_bht_o = (confidence_counter > THRESHOLD[COUNTER_WIDTH-1:0]);

endmodule
