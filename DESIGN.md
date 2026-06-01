# Design Document

## Approach

The project implements a FIR text analyzer rather than relying on Flang internal C++ FIR APIs. It reads Flang-generated `.fir` text and scans for `fir.do_loop` blocks and `fir.store` operations.

## Steps

1. Read the FIR file line by line.
2. Track loop nesting using brace depth.
3. Detect `fir.do_loop` declarations and assign loop IDs.
4. For each loop body, detect `fir.store` operations.
5. Extract the memory target operand of each `fir.store`.
6. Track unique write targets for each loop.
7. Classify the loop as:
   - `Likely Parallelizable` when every store writes a unique target.
   - `Not Safe` when any target is written more than once.

## Assumptions

- The FIR text format preserves `fir.do_loop` and `fir.store` keywords.
- The second operand of `fir.store` is the memory target.
- Repeated memory target strings indicate a potential write-after-write dependency.

## Alternatives Considered

- Using Flang/MLIR C++ APIs directly: rejected because Debian packaged LLVM/Flang headers caused build issues.
- Using a full FIR parser: unnecessary for this assignment, and more complex than required.
- Implementing a conservative alias analysis: beyond the scope of the assignment.

## Why This Design

This approach satisfies the assignment requirements while avoiding dependencies on internal FIR headers. It remains compatible with standard Linux build tools and is easy to explain in the project report.
