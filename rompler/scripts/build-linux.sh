#!/usr/bin/env bash
# Build ProgRompler (and its offline test) on Linux: Ubuntu/Debian PC or Raspberry Pi OS 64-bit.
#   scripts/build-linux.sh deps     install the compiler and libraries (needs sudo)
#   scripts/build-linux.sh          configure + build + run the offline test
#   scripts/build-linux.sh app      build only the app
# Environment: BUILD_DIR (default build-linux), JOBS (default: number of cores, max 4 on a Pi)
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD_DIR="${BUILD_DIR:-build-linux}"
if [ -z "${JOBS:-}" ]; then
  JOBS=$(nproc)
  # the Pi runs out of memory compiling sfizz and JUCE with many parallel jobs
  if grep -qi "raspberry" /proc/device-tree/model 2>/dev/null && [ "$JOBS" -gt 3 ]; then JOBS=3; fi
fi

if [ "${1:-}" = "deps" ]; then
  sudo apt-get update
  sudo apt-get install -y build-essential cmake ninja-build pkg-config git \
    libasound2-dev libjack-jackd2-dev \
    libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libxcomposite-dev \
    libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
  exit 0
fi

cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DROMPLER_WITH_SFIZZ=ON -DROMPLER_WITH_SETBFREE=ON
if [ "${1:-}" = "app" ]; then
  cmake --build "$BUILD_DIR" --target ProgRompler -j "$JOBS"
else
  cmake --build "$BUILD_DIR" -j "$JOBS"
  # needs the converted SFZ library (../sf2_sfz); skipped parts say so
  "$BUILD_DIR/RomplerTest_artefacts/Release/RomplerTest" 2>/dev/null \
    || "$BUILD_DIR/RomplerTest_artefacts/RomplerTest"
fi
echo "Built: $BUILD_DIR/ProgRompler_artefacts/ProgRompler"
