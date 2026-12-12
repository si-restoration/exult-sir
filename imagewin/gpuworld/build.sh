#!/bin/sh
# Build the R0 spike harness (not part of the engine build).
#   imagewin/gpuworld/build.sh [OUT_BINARY]
# Needs SDL 3.4+ and libpng (pkg-config), macOS (the shaders are the Metal versions;
# make them again with spv_to_msl.py and spirv-cross).
set -eu
cd "$(dirname "$0")"
OUT=${1:-/tmp/gpu-spike-run/gpuworld_spike}
clang++ -std=c++17 -O2 -Wall -Wextra -I. $(pkg-config --cflags sdl3 libpng) gpuworld_spike.cc \
	$(pkg-config --libs sdl3 libpng) -o "$OUT"
echo "built $OUT"
