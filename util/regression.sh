#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build_dir="${APR_REGRESSION_BUILD:-build-regression}"
cmake -S . -B "$build_dir" -DAPR_TESTS_ONLY=ON -DBUILD_TESTING=ON "$@"
cmake --build "$build_dir" -j4
ctest --test-dir "$build_dir" --output-on-failure
