#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
./tools/build.sh
if [[ -d /mnt/wslg && -n "${WAYLAND_DISPLAY:-}" && -z "${SDL_VIDEODRIVER:-}" ]]; then
  # XWayland honors the requested side-by-side placement.
  if [[ ${1:-} == --pair || ${1:-} == --device ]]; then
    export SDL_VIDEODRIVER=x11,wayland
  else
    export SDL_VIDEODRIVER=wayland,x11
  fi
fi
if [[ ${1:-} == --pair ]]; then
  ./build/sentinel --device CORVO &
  first=$!
  ./build/sentinel --device ALFA &
  second=$!
  trap 'kill "$first" "$second" 2>/dev/null || true' INT TERM
  result=0
  wait "$first" || result=$?
  wait "$second" || result=$?
  exit "$result"
fi
exec ./build/sentinel "$@"
