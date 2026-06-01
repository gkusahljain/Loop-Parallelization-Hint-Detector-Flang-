#!/usr/bin/env bash
set -e

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$PROJECT_ROOT"

mkdir -p build
cd build
cmake ..
cmake --build .

echo "Build completed: $PROJECT_ROOT/build/LoopParallelizationHintDetector"
