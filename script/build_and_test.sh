#!/usr/bin/env bash
set -euo pipefail

WORK_PATH="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_PATH="${WORK_PATH}/build"

CMAKE_EXTRA_ARGS=()
if [[ "$(uname -s)" == "Darwin" ]] && [[ -x "/Library/Developer/CommandLineTools/usr/bin/clang++" ]]; then
  if ! xcrun --find clang++ >/dev/null 2>&1; then
    export PATH="/Library/Developer/CommandLineTools/usr/bin:${PATH}"
    CMAKE_EXTRA_ARGS+=(
      "-DCMAKE_CXX_COMPILER=/Library/Developer/CommandLineTools/usr/bin/clang++"
      "-DCMAKE_MAKE_PROGRAM=/Library/Developer/CommandLineTools/usr/bin/make"
      "-DCMAKE_OSX_SYSROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"
    )
  fi
fi

cmake -S "${WORK_PATH}" -B "${BUILD_PATH}" \
  -DPRISM_MW_BUILD_TESTS=ON \
  -DPRISM_MW_BUILD_EXAMPLES=ON \
  "${CMAKE_EXTRA_ARGS[@]+"${CMAKE_EXTRA_ARGS[@]}"}"

cmake --build "${BUILD_PATH}" -j
ctest --test-dir "${BUILD_PATH}" --output-on-failure
