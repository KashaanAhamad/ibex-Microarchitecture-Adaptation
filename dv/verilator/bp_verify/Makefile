VERILATOR  ?= verilator
RTL_DIR     = ../../../rtl
VENDOR_DIR  = ../../../vendor/lowrisc_ip

# Common Verilator flags
VFLAGS  = --cc --exe --build -j 0
VFLAGS += --trace
VFLAGS += -Wno-fatal -Wno-WIDTHEXPAND -Wno-WIDTHTRUNC -Wno-UNUSEDSIGNAL
VFLAGS += -Wno-UNOPTFLAT -Wno-CASEINCOMPLETE -Wno-UNUSEDPARAM
VFLAGS += --public-flat-rw
VFLAGS += --timescale 1ns/1ps

# Include paths for prim_assert and dv macros
VINC  = -I$(VENDOR_DIR)/ip/prim/rtl
VINC += -I$(VENDOR_DIR)/dv/sv/dv_utils
VINC += -I.

# ---- Targets ----
.PHONY: all clean test_bht test_predictor_select test_pmu test_branch_predict test_bht_directed test_edge_cases

all: test_bht test_predictor_select test_pmu test_branch_predict test_bht_directed test_edge_cases

# L1: BHT unit tests
test_bht: obj_dir_bht/Vibex_bht
	@echo ""
	@obj_dir_bht/Vibex_bht

obj_dir_bht/Vibex_bht: tb_bht.cpp $(RTL_DIR)/ibex_bht.sv test_common.h
	$(VERILATOR) $(VFLAGS) \
		--top-module ibex_bht \
		--Mdir obj_dir_bht \
		$(RTL_DIR)/ibex_bht.sv \
		tb_bht.cpp

# L1: Predictor Select unit tests
test_predictor_select: obj_dir_ps/Vibex_predictor_select
	@echo ""
	@obj_dir_ps/Vibex_predictor_select

obj_dir_ps/Vibex_predictor_select: tb_predictor_select.cpp $(RTL_DIR)/ibex_predictor_select.sv test_common.h
	$(VERILATOR) $(VFLAGS) \
		--top-module ibex_predictor_select \
		--Mdir obj_dir_ps \
		$(RTL_DIR)/ibex_predictor_select.sv \
		tb_predictor_select.cpp

# L1: PMU unit tests
test_pmu: obj_dir_pmu/Vibex_pmu
	@echo ""
	@obj_dir_pmu/Vibex_pmu

obj_dir_pmu/Vibex_pmu: tb_pmu.cpp $(RTL_DIR)/ibex_pmu.sv test_common.h
	$(VERILATOR) $(VFLAGS) \
		--top-module ibex_pmu \
		--Mdir obj_dir_pmu \
		$(RTL_DIR)/ibex_pmu.sv \
		tb_pmu.cpp

# L1: Branch Predict unit tests
test_branch_predict: obj_dir_bp/Vibex_branch_predict
	@echo ""
	@obj_dir_bp/Vibex_branch_predict

obj_dir_bp/Vibex_branch_predict: tb_branch_predict.cpp $(RTL_DIR)/ibex_branch_predict.sv $(RTL_DIR)/ibex_pkg.sv test_common.h
	$(VERILATOR) $(VFLAGS) $(VINC) \
		--top-module ibex_branch_predict \
		--Mdir obj_dir_bp \
		$(RTL_DIR)/ibex_pkg.sv \
		$(RTL_DIR)/ibex_branch_predict.sv \
		tb_branch_predict.cpp

# L2: BHT directed pattern tests
test_bht_directed: obj_dir_bht_dir/Vibex_bht
	@echo ""
	@obj_dir_bht_dir/Vibex_bht

obj_dir_bht_dir/Vibex_bht: tb_bht_directed.cpp $(RTL_DIR)/ibex_bht.sv test_common.h
	$(VERILATOR) $(VFLAGS) \
		--top-module ibex_bht \
		--Mdir obj_dir_bht_dir \
		$(RTL_DIR)/ibex_bht.sv \
		tb_bht_directed.cpp

# L3: Edge case tests (BHT-focused)
test_edge_cases: obj_dir_edge/Vibex_bht
	@echo ""
	@obj_dir_edge/Vibex_bht

obj_dir_edge/Vibex_bht: tb_edge_cases.cpp $(RTL_DIR)/ibex_bht.sv test_common.h
	$(VERILATOR) $(VFLAGS) \
		--top-module ibex_bht \
		--Mdir obj_dir_edge \
		$(RTL_DIR)/ibex_bht.sv \
		tb_edge_cases.cpp

clean:
	rm -rf obj_dir_bht obj_dir_ps obj_dir_pmu obj_dir_bp obj_dir_bht_dir obj_dir_edge
	rm -f *.vcd
