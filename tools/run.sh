#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
./tools/build.sh
if [[ -d /mnt/wslg && -n "${WAYLAND_DISPLAY:-}" && -z "${SDL_VIDEODRIVER:-}" ]]; then
  export SDL_VIDEODRIVER=wayland,x11
fi
exec ./build/sentinel
