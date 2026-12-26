#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cmake -S "$ROOT" -B "$ROOT/build-core" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFAS1_BUILD_TESTS=ON
cmake --build "$ROOT/build-core"
ctest --test-dir "$ROOT/build-core" --output-on-failure
