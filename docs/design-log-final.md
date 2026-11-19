# Final Project Design Log — in progress

**P2/P3 code used:** our existing implementations; both reference options OFF.
**Tools used:** Codex generated starter-migration documentation and tests and
will record implementation work as each part is completed. GCC/CMake and
ASan/UBSan are used on WSL Linux. The final specification restricts AI-generated
graded data structures; this record does not claim otherwise.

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
