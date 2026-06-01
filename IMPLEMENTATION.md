# Implementation Document

## Overview

The analyzer is implemented in `src/LoopParallelizationPass.cpp` using standard C++17. It performs text-based parsing of FIR files and does not require LLVM or Flang internal libraries.

## Key Implementation Details

- `trim` removes leading/trailing whitespace.
- `removeLineComment` strips line comments starting with `//` or `#`.
- `splitOperands` breaks FIR operation operand lists while respecting nested parentheses.
- `extractStoreTargets` finds all `fir.store` operations on a line and extracts the second operand, which is assumed to be the memory target.
- Loop nesting is tracked using `{` and `}` brace depth.
- Each `fir.do_loop` is assigned a loop number and a `bodyDepth` based on the current brace nesting.
- Active loops receive store counts and target tracking until the loop body closes.

## FIR/LLVM Context

- The analyzer detects `fir.do_loop` and `fir.store` names in FIR text.
- It does not depend on `FIRDialect.h`, `FIROps.h`, or any MLIR/LLVM header files.
- This avoids Debian packaging and compatibility issues associated with Flang internal headers.

## Files

- `src/LoopParallelizationPass.cpp` - main analyzer implementation
- `CMakeLists.txt` - simple CMake configuration for a standalone executable
- `scripts/build.sh` - builds the project
- `scripts/run.sh` - generates example FIR files and runs the analyzer

## Notes

The analyzer intentionally uses a simple heuristic:
- repeated memory targets imply a possible write dependency
- unique memory targets imply a likely parallelizable loop

This is in line with the assignment's dependency detection requirement.
