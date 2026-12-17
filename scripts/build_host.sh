#!/bin/bash
# Rebuild the WA1-specific host objects and relink, using a prepared work tree.
#
# This does NOT generate recomp/*.c and does NOT build pcrecomp's obj_hle/*.o.
# Those are prerequisites; see docs/BUILD.md.
#
# Usage: scripts/build_host.sh /path/to/wa1-worktree

set -euo pipefail

W="${1:?usage: build_host.sh /path/to/wa1-worktree}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PC="${PCRECOMP:-/root/workspace/pcrecomp}"

CFLAGS="-O2 -I$PC/runtime/recomp32 -I$PC/runtime/win32hle $(pkg-config --cflags sdl2 SDL2_ttf freetype2)"

mkdir -p "$W/obj"
gcc -c $CFLAGS -o "$W/obj/main.o" "$ROOT/host/main.c"
gcc -c $CFLAGS -o "$W/obj/wa1_shims.o" "$ROOT/host/wa1_shims.c"
gcc -c $CFLAGS -o "$W/obj/wa1_audio.o" "$ROOT/host/wa1_audio.c"

gcc -o "$W/wa1_host" \
  "$W/obj/main.o" \
  "$W/obj"/recomp_*.o \
  "$W/obj/wa1_shims.o" \
  "$W/obj/wa1_audio.o" \
  "$W/obj_hle"/*.o \
  $(pkg-config --libs sdl2 SDL2_ttf freetype2) \
  -lpthread -lm -ldl

echo "built $W/wa1_host"
