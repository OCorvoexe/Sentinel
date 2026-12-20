#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
cmake -S . -B build -G Ninja
