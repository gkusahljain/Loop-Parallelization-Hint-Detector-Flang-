# Loop Parallelization Hint Detector (Flang / FIR)

A submission-ready GitHub repository for a college mini-project that analyzes Flang-generated `.fir` files to classify loops as `Likely Parallelizable` or `Not Safe` based on repeated memory store targets.

## Project Structure

- `CMakeLists.txt` - project build configuration
- `src/LoopParallelizationPass.cpp` - FIR text analyzer implementation
- `scripts/build.sh` - build script
- `scripts/run.sh` - sample execution script
- `testcases/parallel.f90` - parallelizable loop example
- `testcases/not_parallel.f90` - non-parallelizable loop example
- `DESIGN.md` - approach, assumptions, and alternatives
- `IMPLEMENTATION.md` - implementation details and LLVM/FIR context
- `EVALUATION.md` - metrics, comparison, and test case results

## Requirements

- Debian 13 WSL (or compatible Linux environment)
- g++ with C++17 support
- CMake 3.15 or newer
- Flang 19.1.7 for FIR generation
- No LLVM/Flang internal headers or libraries required to compile the analyzer

## Build

```bash
cd LoopParallelizationHintDetector
mkdir -p build
cd build
cmake ..
cmake --build .
```

Or run the provided build script:

```bash
cd LoopParallelizationHintDetector
./scripts/build.sh
```

## Run

Generate FIR from a test case using Flang:

```bash
flang-new-19 -fc1 -emit-fir testcases/parallel.f90 -o parallel.fir
flang-new-19 -fc1 -emit-fir testcases/not_parallel.f90 -o not_parallel.fir
```

Analyze the generated FIR files:

```bash
./build/LoopParallelizationHintDetector parallel.fir
./build/LoopParallelizationHintDetector not_parallel.fir
```

Or use the sample run script:

```bash
./scripts/run.sh
```

## Expected Output

```text
Loop #1
Stores Found: 1
Status: Likely Parallelizable

Loop #2
Stores Found: 3
Status: Not Safe
Reason: Repeated write target detected
```

## Assignment Requirements Included

- Traversal of FIR loop blocks (`fir.do_loop`)
- Detection of `fir.store` operations inside loops
- Memory target tracking for repeated writes
- Loop classification into `Likely Parallelizable` or `Not Safe`
- No use of Flang internal C++ FIR headers
- Standalone project buildable with g++ and CMake
- Sample test cases and execution documentation
