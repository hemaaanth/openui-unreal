#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
npm ci --prefix tools/oracle --ignore-scripts --no-audit --no-fund
cmake -S . -B build/oracle -DCMAKE_BUILD_TYPE=Release -DOPENUI_BUILD_EXAMPLES=OFF -DOPENUI_BUILD_TESTS=ON
cmake --build build/oracle --target openui-dump --parallel 4
node tools/oracle/compare.mjs build/oracle/core/openui-dump
