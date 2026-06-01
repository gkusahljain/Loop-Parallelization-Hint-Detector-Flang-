#!/usr/bin/env bash
set -e

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$PROJECT_ROOT"

if [ ! -f build/LoopParallelizationHintDetector ]; then
  echo "Executable not found. Run ./scripts/build.sh first."
  exit 1
fi

# Generate FIR for example test cases
flang-new-19 -fc1 -emit-fir testcases/parallel.f90 -o build/parallel.fir
flang-new-19 -fc1 -emit-fir testcases/not_parallel.f90 -o build/not_parallel.fir

# Run analyzer on generated FIR files
./build/LoopParallelizationHintDetector build/parallel.fir
./build/LoopParallelizationHintDetector build/not_parallel.fir
