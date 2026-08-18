#!/bin/bash
# Run all Verilator-based verification tests for custom Ibex branch prediction modules
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

echo "========================================================"
echo " Ibex Branch Prediction Verification Suite"
echo "========================================================"
echo ""

PASS=0
FAIL=0
SUITES=("test_bht" "test_predictor_select" "test_pmu" "test_branch_predict" "test_bht_directed" "test_edge_cases")
LABELS=("L1: BHT Unit" "L1: Predictor Select" "L1: PMU" "L1: Branch Predict" "L2: BHT Directed" "L3: Edge Cases")

for i in "${!SUITES[@]}"; do
    suite="${SUITES[$i]}"
    label="${LABELS[$i]}"
    echo "--------------------------------------------------------"
    echo " Building & Running: $label"
    echo "--------------------------------------------------------"
    if make "$suite" 2>&1; then
        echo -e "\033[1;32m  ✓ $label: BUILD+RUN OK\033[0m"
        PASS=$((PASS + 1))
    else
        echo -e "\033[1;31m  ✗ $label: FAILED\033[0m"
        FAIL=$((FAIL + 1))
    fi
    echo ""
done

echo "========================================================"
echo " SUMMARY"
echo "========================================================"
echo " Suites passed: $PASS / $((PASS + FAIL))"
if [ $FAIL -gt 0 ]; then
    echo -e "\033[1;31m RESULT: $FAIL SUITE(S) FAILED\033[0m"
    exit 1
else
    echo -e "\033[1;32m RESULT: ALL SUITES PASSED\033[0m"
    exit 0
fi
