# Evaluation Document

## Metrics

- Build success: Verified with `g++ -std=c++17` and CMake-compatible build commands.
- Runtime success: Verified by running the executable on sample FIR input.
- Correctness: Demonstrated by classifying loops based on repeated `fir.store` targets.

## Test Cases

- `testcases/parallel.f90` - contains a loop with unique stores and should be classified as `Likely Parallelizable`.
- `testcases/not_parallel.f90` - contains a loop with a sequential dependency and should be classified as `Not Safe`.

## Sample Results

When running the analyzer on a sample FIR file containing two loops:

```text
Loop #1
Stores Found: 1
Status: Likely Parallelizable

Loop #2
Stores Found: 3
Status: Not Safe
Reason: Repeated write target detected
```

## Comparison

| Approach | Build Complexity | Dependency Coverage | Suitability |
|---|---|---|---|
| FIR text parsing | Low | Simple heuristics | Good for assignment/demo |
| Full MLIR/FIR API | High | Precise, full IR understanding | Not feasible with Debian packaged LLVM |

## Limitations

- The analyzer is heuristic-based and does not perform full alias analysis.
- It may over-report dependencies when store target syntax differs but refers to the same memory.
- It does not analyze read-after-write or cross-iteration aliasing beyond repeated explicit store targets.

## Conclusion

This project meets the assignment goals with a working, portable text-based FIR analyzer and clear documentation for build, execution, and evaluation.
