`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Company: 
// Engineer: 
// 
// Create Date: 08.04.2026 01:48:00
// Design Name: 
// Module Name: ibex_bht
// Project Name: 
// Target Devices: 
// Tool Versions: 
// Description: 
// 
// Dependencies: 
// 
// Revision:
// Revision 0.01 - File Created
// Additional Comments:
// 
//////////////////////////////////////////////////////////////////////////////////


module ibex_bht #(
  parameter int BHT_ENTRIES = 32,
  parameter int INDEX_BITS  = $clog2(BHT_ENTRIES)
)(
  input  logic         clk_i,
  input  logic         rst_ni,

  // Prediction (IF stage)
  input  logic [31:0]  pc_i,
  output logic         predict_taken_o,

  // Update (EX stage / controller)
  input  logic         update_valid_i,
  input  logic [31:0]  update_pc_i,
  input  logic         actual_taken_i
);

  logic [1:0] bht [BHT_ENTRIES];

  // Indexing
  logic [INDEX_BITS-1:0] index_pred;
  logic [INDEX_BITS-1:0] index_update;

  assign index_pred   = pc_i[INDEX_BITS+1:2];     // word aligned
  assign index_update = update_pc_i[INDEX_BITS+1:2];

  // Prediction
  assign predict_taken_o = bht[index_pred][1]; // MSB decides

  // Update
  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      foreach (bht[i])
        bht[i] <= 2'b01; // weakly not taken (good default)
    end else if (update_valid_i) begin
      unique case ({actual_taken_i, bht[index_update]})
        // Taken
        3'b1_00: bht[index_update] <= 2'b01;
        3'b1_01: bht[index_update] <= 2'b10;
        3'b1_10: bht[index_update] <= 2'b11;
        3'b1_11: bht[index_update] <= 2'b11;

        // Not Taken
        3'b0_11: bht[index_update] <= 2'b10;
        3'b0_10: bht[index_update] <= 2'b01;
        3'b0_01: bht[index_update] <= 2'b00;
        3'b0_00: bht[index_update] <= 2'b00;
      endcase
    end
  end

endmodule