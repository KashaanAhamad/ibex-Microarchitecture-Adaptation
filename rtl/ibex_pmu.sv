`timescale 1ns / 1ps
//////////////////////////////////////////////////////////////////////////////////
// Company: 
// Engineer: 
// 
// Create Date: 06.03.2026 15:34:14
// Design Name: 
// Module Name: ibex_pmu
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


module ibex_pmu(
    input logic clk,
    input logic rst_n,
    
    input logic branch_set_i,
    input logic branch_not_set_i,
    input logic jump_set_i,
    input logic instr_bp_taken_i,
    
    output logic [31:0] branch_count_o,
    output logic [31:0] branch_mispredict_count_o,
    output logic [31:0] jump_count_o,
    output logic [63:0] cycle_count_o   // FIXED
);

logic branch_mispredict;
logic branch_event;
logic jump_event;

assign branch_event = branch_set_i | branch_not_set_i;
assign jump_event   = jump_set_i;

assign branch_mispredict =
        (branch_set_i && !instr_bp_taken_i) ||
        (instr_bp_taken_i && branch_not_set_i);

always_ff @(posedge clk or negedge rst_n) begin
    if(!rst_n) begin
        branch_count_o <= 0;
        branch_mispredict_count_o <= 0;
        jump_count_o <= 0;
        cycle_count_o <= 0;
    end
    else begin
        
        cycle_count_o <= cycle_count_o + 1;
        
        if(branch_event)
            branch_count_o <= branch_count_o + 1;
        
        if(branch_mispredict)
            branch_mispredict_count_o <= branch_mispredict_count_o + 1;
        
        if(jump_event)
            jump_count_o <= jump_count_o + 1;
    end
end

endmodule