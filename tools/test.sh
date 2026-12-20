#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
./tools/build.sh
ctest --test-dir build --output-on-failure
