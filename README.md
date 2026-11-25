# ECE 309 Final Project

This C++17 harness adds memory, context selection, simulated command policies,
and skill loading to Project 3. Development follows the eleven parts in
`tasks/todo.md`. Parts 1–2 are complete: final starter migration and MinHeap/top_k.
The eight existing P2/P3 implementation files are retained. Both instructor-reference options are OFF.

## Linux / WSL build

```bash
cmake -S . -B build-final -DUSE_P2_REFERENCE=OFF -DUSE_P3_REFERENCE=OFF -DMH_WERROR=ON -DMH_SANITIZE=ON
cmake --build build-final -j 4
(cd build-final && ctest -R 'p2_regression|p3_tool_loop|p3_hidden' --output-on-failure)
./build-final/test_final heap_
./build-final/test_final lru_
./build-final/test_final bst_
```

The `p3_hidden` target runs our retained 31-test P3 suite; despite its supplied
CMake name, these are our earlier tests, not instructor hidden tests.
The other final-project implementations remain starter stubs, so the full
`test_final` and new end-to-end sessions are expected to fail until later parts.
No tests are disabled or expected outputs regenerated.

The starter layout and commands are documented in `docs/final-starter-README.md`.
The previous README is archived in `docs/project3-readme.md`. Earlier projects'
files and documentation are retained; CMake selects only current sources.
`github.txt` points to the existing repository. Regenerate the submission ZIP
only when the final project is complete.

Commands requested through run_command are simulated by the provided code,
not executed.

## Part 2 checkpoint

The heap uses a vector with manual sift-up and sift-down. All comparisons go
through the supplied comparator. top_k holds at most k entries, then pops and
reverses them to return the largest first. No sorting or library heap is used
in the implementation.

Ten heap tests pass, including empty exceptions, duplicates, clear/reuse,
interleaved operations, greater/lambda comparators, records without operator<,
move-only heap elements, seeded random results against sorting, and a linear
comparison bound for k=1. All 54 earlier unit/integration cases and seven
previous CLI sessions pass. The final-suite checkpoint is 10/17 cases and
7/11 CLI sessions: the remaining starter components are not implemented yet.
The final verification run reports no compiler warnings or sanitizer findings.
Timing measurements remain scheduled for part 9.

## Part 3 checkpoint

The LRU uses a hash map and a hand-written doubly linked list. Six LRU tests
pass with ASan/UBSan, including 20,000 seeded operations against an independent
reference model, zero/one capacity, updates, erase positions, stats, and
move-only values. Run them with ./build-final/test_final lru_.

## Part 4 checkpoint

MemoryIndex is an unbalanced pointer-based BST. Insert/find/remove walk down
the tree; two-child removal uses the smallest record in the right subtree,
preserving its right child. Traversal, height, and cleanup use recursion.
The required 5,000-node sequential tree passes under Linux sanitizers.

All seven BST tests pass, including 6,000 seeded operations against std::map,
root/leaf/one-child/two-child deletion, duplicate rejection, sorted traversal,
a known height, clear/reuse, and MemoryStore save/load/recall.

Current full checkpoint: 23/28 final tests and 8/11 CLI sessions pass, including
memory_demo. All 54 earlier regression cases pass. The remaining five final
tests and three demos depend on unfinished context, policies, graph, and index
parts. GCC builds with warnings as errors; no ASan/UBSan findings occurred.
The ordered-versus-shuffled height measurement remains scheduled for part 9.
