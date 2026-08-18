# Test Cases: ibex_branch_predict (Static Branch Predictor)
# File: tb_branch_predict.sv

---

## Module Overview

`ibex_branch_predict` is a **purely combinational** module that statically predicts
whether an instruction is a branch or jump, and where it will go, based solely on
instruction encoding and current PC. No history is used.

**Static Prediction Rules:**
- `JAL` / `C.J`  (unconditional jumps) → always predicted **TAKEN**
- Conditional branch with **negative** offset → predicted **TAKEN** (likely a loop)
- Conditional branch with **positive** offset → predicted **NOT-TAKEN**
- All other instructions → not a branch/jump, no prediction

**Ports Summary:**
| Port                   | Dir | Meaning                               |
|------------------------|-----|---------------------------------------|
| fetch_rdata_i [31:0]   | In  | Raw 32-bit instruction word           |
| fetch_pc_i [31:0]      | In  | PC of the instruction                 |
| fetch_valid_i          | In  | Instruction is valid (enable)         |
| predict_branch_taken_o | Out | Prediction: 1 = Taken                 |
| predict_branch_pc_o    | Out | Predicted target address              |
| predict_is_branch_o    | Out | Instruction is a conditional branch   |
| predict_is_jump_o      | Out | Instruction is an unconditional jump  |

---

## Instruction Encodings Used

| Constant Name       | Hex Value    | Instruction             |
|---------------------|--------------|-------------------------|
| INSTR_JAL_ZERO      | 0x0000006F   | JAL x0, 0               |
| INSTR_JAL_BACKWARD  | 0xFFDFF0EF   | JAL x1, -4              |
| INSTR_BEQ_BACKWARD  | 0xFE000EE3   | BEQ x0, x0, -4          |
| INSTR_BEQ_FORWARD   | 0x00000463   | BEQ x0, x0, +8          |
| INSTR_NOP           | 0x00000013   | ADDI x0, x0, 0 (NOP)   |
| INSTR_LUI           | 0x123450B7   | LUI x1, 0x12345         |
| INSTR_CJ            | 0x0000A001   | C.J (compressed jump)   |
| INSTR_CBEQZ_BACK    | 0x0000D001   | C.BEQZ, backward offset |
| INSTR_CBEQZ_FWD     | 0x0000C001   | C.BEQZ, forward offset  |

---

## Test Case Table

| Test ID  | Test Name                          | Category         |
|----------|------------------------------------|------------------|
| BP-001   | JAL Always Taken                   | Functional       |
| BP-002   | Backward Branch Predicted Taken    | Functional       |
| BP-003   | Forward Branch Not Predicted Taken | Functional       |
| BP-004   | Non-Branch Instruction             | Functional       |
| BP-005   | Compressed Jump (C.J)              | Compressed ISA   |
| BP-006   | Compressed Backward Branch         | Compressed ISA   |
| BP-007   | Compressed Forward Branch          | Compressed ISA   |
| BP-008   | Fetch Valid Gating                 | Control          |
| BP-009   | Branch Target PC Calculation       | Arithmetic       |
| BP-SVA1  | One-Hot Instruction Type           | Structural (SVA) |
| BP-SVA2  | No Taken Without Valid             | Structural (SVA) |

---

## Detailed Test Cases

---

### BP-001: JAL Always Taken

**Objective:** Verify that unconditional jump instructions (`JAL`, backward `JAL`) are always classified as a jump and predicted taken.

**Stimulus Pattern:**
```
fetch_rdata_i = JAL_ZERO, fetch_pc_i = 0x1000, fetch_valid_i = 1 → evaluate
fetch_rdata_i = JAL_BACKWARD, fetch_pc_i = 0x2000, fetch_valid_i = 1 → evaluate
```

**Test Inputs → Expected Outputs:**

| Instruction    | predict_taken | predict_is_jump | predict_is_branch |
|----------------|---------------|-----------------|-------------------|
| JAL x0, 0      | 1             | 1               | 0                 |
| JAL x1, -4     | 1             | 1               | 0                 |

**Pass Criteria:** Both `JAL` variants predict taken, classified as jump (not branch).

---

### BP-002: Backward Branch Predicted Taken

**Objective:** Verify the static rule: conditional branch with a **negative** offset is predicted taken (backward branches are likely loop closures).

**Instruction Used:** `BEQ x0, x0, -4` → opcode=BRANCH, immediate bit[31]=1 (negative)

**Stimulus:**
```
fetch_rdata_i = BEQ_BACKWARD (0xFE000EE3)
fetch_pc_i = 0x1000
fetch_valid_i = 1
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 1        |
| predict_is_branch_o       | 1        |
| predict_is_jump_o         | 0        |

**Pass Criteria:** Backward conditional branch correctly predicted as taken and classified as a branch.

---

### BP-003: Forward Branch Not Predicted Taken

**Objective:** Verify the static rule: conditional branch with a **positive** offset is predicted NOT taken.

**Instruction Used:** `BEQ x0, x0, +8` → opcode=BRANCH, immediate bit[31]=0 (positive)

**Stimulus:**
```
fetch_rdata_i = BEQ_FORWARD (0x00000463)
fetch_pc_i = 0x1000
fetch_valid_i = 1
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 0        |
| predict_is_branch_o       | 1        |
| predict_is_jump_o         | 0        |

**Pass Criteria:** Forward conditional branch predicted NOT taken; correctly classified as a branch.

---

### BP-004: Non-Branch Instruction

**Objective:** Verify the predictor outputs all zeros for instructions that are neither branches nor jumps.

**Instructions Tested:**
1. `NOP` (ADDI x0, x0, 0) — opcode = OP_IMM
2. `LUI x1, 0x12345` — opcode = LUI

**Stimulus Pattern (for each instruction):**
```
fetch_rdata_i = <instr>, fetch_pc_i = 0x1000, fetch_valid_i = 1
```

**Expected Outputs (both instructions):**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 0        |
| predict_is_branch_o       | 0        |
| predict_is_jump_o         | 0        |

**Pass Criteria:** Non-control-flow instructions produce zero prediction outputs.

---

### BP-005: Compressed Jump (C.J)

**Objective:** Verify that the 16-bit RVC `C.J` instruction is correctly identified as an unconditional jump and predicted taken.

**Instruction Used:** `C.J` → bits[15:13]=101, bits[1:0]=01

**Stimulus:**
```
fetch_rdata_i = 0x0000A001
fetch_pc_i = 0x1000
fetch_valid_i = 1
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 1        |
| predict_is_jump_o         | 1        |
| predict_is_branch_o       | 0        |

**Pass Criteria:** `C.J` treated identically to `JAL` — always predicted taken, classified as a jump.

---

### BP-006: Compressed Backward Branch (C.BEQZ)

**Objective:** Verify that compressed `C.BEQZ` with a **backward offset** (bit[12]=1) is predicted taken.

**Instruction Used:** `C.BEQZ` with backward offset → bits[15:13]=110, bit[12]=1, bits[1:0]=01

**Stimulus:**
```
fetch_rdata_i = 0x0000D001
fetch_pc_i = 0x1000
fetch_valid_i = 1
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 1        |
| predict_is_branch_o       | 1        |
| predict_is_jump_o         | 0        |

**Pass Criteria:** Compressed backward branch applies the same static prediction rule as uncompressed `BEQ`.

---

### BP-007: Compressed Forward Branch (C.BEQZ)

**Objective:** Verify that compressed `C.BEQZ` with a **forward offset** (bit[12]=0) is predicted NOT taken.

**Instruction Used:** `C.BEQZ` with forward offset → bits[15:13]=110, bit[12]=0, bits[1:0]=01

**Stimulus:**
```
fetch_rdata_i = 0x0000C001
fetch_pc_i = 0x1000
fetch_valid_i = 1
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 0        |
| predict_is_branch_o       | 1        |

**Pass Criteria:** Compressed forward branch predicted NOT taken — consistent with uncompressed rule.

---

### BP-008: Fetch Valid Gating

**Objective:** Verify that `fetch_valid_i = 0` suppresses all prediction outputs, even when the instruction word contains a valid branch encoding.

**Stimulus:**
```
fetch_rdata_i = JAL_ZERO (would normally predict taken)
fetch_pc_i = 0x1000
fetch_valid_i = 0    ← key: disabled
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| predict_branch_taken_o    | 0        |

**Pass Criteria:** No prediction is output while `fetch_valid_i` is low, regardless of instruction content.

---

### BP-009: Branch Target PC Calculation

**Objective:** Verify the combinational adder correctly computes `predict_branch_pc_o = fetch_pc_i + sign_extended_immediate`.

**Test Case Used:** `BEQ x0, x0, +8`
- PC = `0x1000`
- Immediate = `+8`
- Expected Target = `0x1000 + 8 = 0x1008`

**Stimulus:**
```
fetch_rdata_i = BEQ_FORWARD (0x00000463)
fetch_pc_i = 0x1000
fetch_valid_i = 1
```

**Expected Outputs:**
| Output               | Expected   |
|----------------------|------------|
| predict_branch_pc_o  | 0x00001008 |

**Pass Criteria:** Predicted target PC matches the manually calculated value exactly.

---

### BP-SVA1: One-Hot Instruction Type (Concurrent SVA)

**Objective:** Structural check — an instruction cannot simultaneously be classified as both a branch and a jump.

**Assertion:**
```systemverilog
property p_onehot_instr;
  @(posedge clk_i) disable iff (!rst_ni)
    fetch_valid_i |-> $onehot0({predict_is_jump_o, predict_is_branch_o});
endproperty
assert property(p_onehot_instr);
```

**What it checks:** At every clock edge where a valid instruction is presented, at most one of `{predict_is_jump_o, predict_is_branch_o}` can be 1.

**Pass Criteria:** No SVA violation fires throughout the entire simulation.

---

### BP-SVA2: No Taken Prediction Without Valid (Concurrent SVA)

**Objective:** Structural check — prediction output can only be 1 when the fetch stage provides a valid instruction.

**Assertion:**
```systemverilog
property p_no_taken_without_valid;
  @(posedge clk_i) disable iff (!rst_ni)
    predict_branch_taken_o |-> fetch_valid_i;
endproperty
assert property(p_no_taken_without_valid);
```

**What it checks:** Whenever `predict_branch_taken_o = 1`, `fetch_valid_i` must also be 1. A taken prediction without a valid fetch is an illegal output state.

**Pass Criteria:** No SVA violation fires throughout the entire simulation.

---
