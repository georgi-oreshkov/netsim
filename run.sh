#!/usr/bin/env bash
# Fresh build of netsim, then start it: deletes build/, configures, compiles, launches the app.
# Usage: ./run.sh            (Debug, the default)
#        ./run.sh Release
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

BUILD_TYPE="${1:-Debug}"

rm -rf build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
cmake --build build
exec ./build/src/netsim
