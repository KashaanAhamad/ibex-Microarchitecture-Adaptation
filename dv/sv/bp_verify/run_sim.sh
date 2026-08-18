#!/bin/bash
set -e

echo "Running SV testbenches..."
make clean
make test_bht
make test_bp
make test_pmu
echo "All tests completed."
