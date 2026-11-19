# Final Project Design Log — in progress

**P2/P3 code used:** our existing implementations; both reference options OFF.
**Tools used:** Codex generated the heap/top_k implementation, tests, and
checkpoint documentation. GCC/CMake and ASan/UBSan ran in WSL Linux. The
specification restricts AI-generated graded structures; this disclosure does
not claim compliance with that restriction.

## Part 1

Imported the final starter, preserving all eight required P2/P3 implementation
files. New provided Message, Tool, harness, tool registration, and main files
replace the P3 infrastructure. Kept the earlier P3 test suite for regression
coverage and archived its README. The active checkout is under
ChatGPT/309/ece309_harness; its GitHub remote is unchanged.

## Remaining design-log sections

The final 700–1,000-word log must include LRU pointer changes, top-k complexity
and timing, BST heights, DFS colors, index timing at 100/1,000/5,000 documents,
a 3–5 sentence threat model, and a design reflection. Measurements must come
from completed runs, not estimates.

Part 1 validation: Linux build with warnings as errors and ASan/UBSan passed.
All three earlier regression suites passed (14 P2, 9 tool-loop, 31 P3 tests).
The eight migrated implementation files match the prior commit exactly.


## Part 2

MinHeap stores entries in a vector. Push sifts toward the parent; pop replaces
the root with the last value and sifts toward the smaller child. Both use the
supplied comparator, including captured lambdas. Empty top/pop throw. top_k
returns early for k=0 and maintains at most k candidates, with the worst on
top. It pops in increasing order and reverses the result. This gives
O(n log k) selection with O(k) additional storage (linear selection when k=1).
No benchmark timing is claimed yet; measurements are planned for part 9.

Before implementation, the heap tests passed 1/10 against the starter. The
first implementation run exposed a use-after-free in the new move-only test:
CHECK_EQ held a reference to an integer owned by a temporary unique_ptr returned
by pop. Keeping each popped unique_ptr in a local variable fixed the test.
The heap implementation did not require a change for that failure. A shell
wrapper also lost its exit-status variable across PowerShell/WSL quoting;
the captured test output still showed the intended failing baseline.

After the fix, 10/10 heap tests passed, including seeded random comparisons and
a comparator-count bound. The full checkpoint retained all 54 P2/P3 test
passes and seven earlier CLI sessions. Seven final starter tests and four new
demos fail because LRU, BST, context, policies, graph, and index are still stubs.
No tests were disabled. The final run had zero compiler warnings and no
ASan/UBSan reports. Logs are in the ignored build-final directory.
