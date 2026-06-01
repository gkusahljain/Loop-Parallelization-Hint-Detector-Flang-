cmake_minimum_required(VERSION 3.15)
project(LoopParallelizationHintDetector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)

add_executable(LoopParallelizationHintDetector
    src/LoopParallelizationPass.cpp
)

# This project uses only standard C++17 and a simple FIR text parser.
# No LLVM, MLIR, or Flang libraries are required for compilation.
