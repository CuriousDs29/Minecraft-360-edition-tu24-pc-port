#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CXX="${CXX:-clang++}"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
"$CXX" -std=c++20 -Wall -Wextra -Werror -O2 -I"$ROOT/runtime/gpu" \
 "$ROOT/runtime/gpu/xenos_gpu_memory.cpp" "$ROOT/runtime/gpu/xenos_pm4_processor.cpp" \
 "$ROOT/runtime/gpu/xenos_command_stream.cpp" "$ROOT/runtime/gpu/xenos_pipeline_state.cpp" \
 "$ROOT/runtime/gpu/xenos_render_backend.cpp" "$ROOT/tests/xenos_pipeline_backend_test.cpp" -o "$TMP/test_stage18"
"$TMP/test_stage18"
