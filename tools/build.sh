#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
if [[ ! -f build/build.ninja ]]; then ./tools/setup.sh; fi
cmake --build build --parallel 8
