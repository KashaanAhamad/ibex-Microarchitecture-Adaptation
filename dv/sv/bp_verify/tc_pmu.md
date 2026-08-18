# Test Cases: ibex_pmu (Performance Monitoring Unit)
# File: tb_pmu.sv

---

## Module Overview

`ibex_pmu` tracks four runtime performance statistics:
- `branch_count_o`          [31:0] — total conditional branches resolved
- `branch_mispredict_count_o` [31:0] — branches where prediction was wrong
- `jump_count_o`            [31:0] — total unconditional jumps executed
- `cycle_count_o`           [63:0] — total clock cycles elapsed

Inputs that drive the counters:
| Input              | Meaning                                             |
|--------------------|-----------------------------------------------------|
| `branch_set_i`     | Branch was resolved as TAKEN                        |
| `branch_not_set_i` | Branch was resolved as NOT-TAKEN                    |
| `jump_set_i`       | An unconditional jump executed                      |
| `instr_bp_taken_i` | Branch predictor predicted TAKEN for this branch    |

---

## Test Case Table

| Test ID  | Test Name                           | Category        |
|----------|-------------------------------------|-----------------|
| PMU-001  | Reset State                         | Reset           |
| PMU-002  | Cycle Counter Increment             | Functional      |
| PMU-003  | Branch Counting (both events)       | Functional      |
| PMU-004  | Mispredict Detection (all 4 cases)  | Functional      |
| PMU-010  | Jump Counting                       | Functional      |
| PMU-011  | Counter Independence                | Independence    |
| PMU-012  | High-Volume Counting (1000 cycles)  | Stress          |
| PMU-SVA  | Monotonic Counter SVA               | Structural      |

---

## Detailed Test Cases

---

### PMU-001: Reset State

**Objective:** Verify all counters initialize to zero after hardware reset.

**Stimulus Pattern:**
```
rst_n = 0 → (2 clock cycles) → rst_n = 1
```

**Inputs at check point:**
| Signal             | Value |
|--------------------|-------|
| branch_set_i       | 0     |
| branch_not_set_i   | 0     |
| jump_set_i         | 0     |
| instr_bp_taken_i   | 0     |

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| branch_count_o            | 0        |
| branch_mispredict_count_o | 0        |
| jump_count_o              | 0        |
| cycle_count_o             | 0        |

**Pass Criteria:** All four counters read exactly `0` immediately after reset deasserts.

---

### PMU-002: Cycle Counter Increment

**Objective:** Verify `cycle_count_o` increments by exactly 1 on every rising clock edge.

**Stimulus Pattern:**
```
Reset → tick 1 → check → tick 2 → check → tick ×8 → check
```

**Test Steps:**
1. Apply reset, then check `cycle_count_o = 0`.
2. Apply 1 rising clock edge → check `cycle_count_o = 1`.
3. Apply 1 more clock edge → check `cycle_count_o = 2`.
4. Apply 8 more clock edges → check `cycle_count_o = 10`.

**Expected Outputs:**
| After N ticks | cycle_count_o |
|---------------|---------------|
| 0 (post-rst)  | 0             |
| 1             | 1             |
| 2             | 2             |
| 10            | 10            |

**Pass Criteria:** Counter matches tick count exactly at each checkpoint.

---

### PMU-003: Branch Counting

**Objective:** Verify `branch_count_o` increments for both `branch_set_i` and `branch_not_set_i` events, but not for idle cycles.

**Stimulus Pattern:**
```
Reset →
  branch_set_i=1 for 1 cycle → check count=1
  branch_not_set_i=1 for 1 cycle → check count=2
  idle cycle → check count=2 (no change)
```

**Sub-Tests:**

| Sub-Test | branch_set_i | branch_not_set_i | Expected branch_count_o |
|----------|-------------|------------------|--------------------------|
| A        | 1           | 0                | 1 (increment)            |
| B        | 0           | 1                | 2 (increment)            |
| C        | 0           | 0                | 2 (unchanged)            |

**Pass Criteria:** Counter increments for either branch event; idle cycles don't change it.

---

### PMU-004: Mispredict Detection

**Objective:** Verify the mispredict detection logic covers all four prediction/resolution combinations.

**Mispredict Logic in RTL:**
```
branch_mispredict = (branch_set_i && !instr_bp_taken_i)   // Taken but predicted NT
                  | (instr_bp_taken_i && branch_not_set_i) // NT but predicted Taken
```

**Stimulus Pattern (4 sub-cases, sequential):**

| Sub-Test | branch_set_i | branch_not_set_i | instr_bp_taken_i | Mispredict? | Expected Count |
|----------|-------------|------------------|-----------------|-------------|----------------|
| Case 1   | 1           | 0                | 0               | YES         | 1              |
| Case 2   | 1           | 0                | 1               | NO          | 1 (unchanged)  |
| Case 3   | 0           | 1                | 1               | YES         | 2              |
| Case 4   | 0           | 1                | 0               | NO          | 2 (unchanged)  |

**Pass Criteria:** All 4 permutations of (actual outcome × prediction) produce the correct increment/no-increment behavior.

---

### PMU-010: Jump Counting

**Objective:** Verify `jump_count_o` increments on `jump_set_i`, and stays stable during idle cycles.

**Stimulus Pattern:**
```
Reset →
  jump_set_i=1 for 1 cycle → check count=1
  jump_set_i=1 for 1 cycle → check count=2
  idle cycle → check count=2 (no change)
```

**Expected Outputs:**
| Step            | jump_count_o |
|-----------------|--------------|
| After jump 1    | 1            |
| After jump 2    | 2            |
| After idle      | 2            |

**Pass Criteria:** Counter increments exactly once per `jump_set_i=1` pulse.

---

### PMU-011: Counter Independence

**Objective:** Verify that triggering a jump event does NOT affect `branch_count_o` or `branch_mispredict_count_o`.

**Stimulus Pattern:**
```
Reset →
  jump_set_i=1 for 1 cycle, all branch signals=0
  → check branch_count=0, mispredict_count=0, jump_count=1
```

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| branch_count_o            | 0        |
| branch_mispredict_count_o | 0        |
| jump_count_o              | 1        |

**Pass Criteria:** Mutually exclusive counters do not interfere with each other.

---

### PMU-012: High-Volume Counting (Stress Test)

**Objective:** Verify counters accumulate correctly over 1000 consecutive cycles.

**Stimulus Pattern:**
```
Reset →
  branch_set_i=1, instr_bp_taken_i=0 (mispredict every cycle)
  repeat for 1000 clock cycles
  → check branch_count=1000, mispredict_count=1000
```

**Test Pattern:** 1000 consecutive **Taken-but-predicted-NT** mispredictions.

**Expected Outputs:**
| Output                    | Expected |
|---------------------------|----------|
| branch_count_o            | 1000     |
| branch_mispredict_count_o | 1000     |

**Pass Criteria:** Counters hold the exact count after 1000 iterations without saturation or drop.

---

### PMU-SVA: Monotonic Counter Properties (SVA)

**Objective:** Structural check — counters must never decrease once reset is deasserted.

**Concurrent Assertions (3 properties):**
```systemverilog
// branch_count_o must never decrease
assert property (@(posedge clk) disable iff (!rst_n)
    branch_count_o >= $past(branch_count_o));

// branch_mispredict_count_o must never decrease
assert property (@(posedge clk) disable iff (!rst_n)
    branch_mispredict_count_o >= $past(branch_mispredict_count_o));

// jump_count_o must never decrease
assert property (@(posedge clk) disable iff (!rst_n)
    jump_count_o >= $past(jump_count_o));
```

**Pass Criteria:** No assertion failures at any simulation time point.

---
