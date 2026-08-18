SIM = iverilog
RTL = ../../../rtl
VENDOR_DIR = ../../../vendor/lowrisc_ip
VINC = -I$(VENDOR_DIR)/ip/prim/rtl -I$(VENDOR_DIR)/dv/sv/dv_utils -I.

.PHONY: all clean test_bht test_bp test_pmu

all: test_bht test_bp test_pmu

test_bht:
	$(SIM) -g2012 -DIVERILOG_NO_COVERGROUP -DIVERILOG_NO_SVA -I$(RTL) tb_bht.sv $(RTL)/ibex_bht.sv -o sim_bht
	vvp sim_bht

test_bp:
	$(SIM) -g2012 -DIVERILOG_NO_COVERGROUP -DIVERILOG_NO_SVA -I$(RTL) $(VINC) tb_branch_predict.sv $(RTL)/ibex_pkg.sv $(RTL)/ibex_branch_predict.sv -o sim_bp
	vvp sim_bp

test_pmu:
	$(SIM) -g2012 -DIVERILOG_NO_COVERGROUP -DIVERILOG_NO_SVA -I$(RTL) tb_pmu.sv $(RTL)/ibex_pmu.sv -o sim_pmu
	vvp sim_pmu

clean:
	rm -f sim_bht sim_bp sim_pmu *.vcd
