#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CXX="${CXX:-clang++}"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
"$CXX" -std=c++20 -Wall -Wextra -Werror -O2 -I"$ROOT/runtime/gpu" \
  "$ROOT/runtime/gpu/xenos_gpu_memory.cpp" \
  "$ROOT/runtime/gpu/xenos_pm4_processor.cpp" \
  "$ROOT/runtime/gpu/xenos_command_stream.cpp" \
  "$ROOT/tests/xenos_command_stream_test.cpp" -o "$TMP/test_stage16"
"$TMP/test_stage16"
