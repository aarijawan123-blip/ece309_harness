# ECE 309 Final Project

This C++17 harness adds memory, context selection, simulated command policies,
and skill loading to Project 3. Development follows the eleven parts in
`tasks/todo.md`. Parts 1-10 are complete through measurement and integration checks: starter migration, heap, LRU, BST, context selection,
command policies, dependency graph, and skill index.
The eight existing P2/P3 implementation files are retained. Both instructor-reference options are OFF.

## Linux / WSL build

```bash
cmake -S . -B build-final -DUSE_P2_REFERENCE=OFF -DUSE_P3_REFERENCE=OFF -DMH_WERROR=ON -DMH_SANITIZE=ON
cmake --build build-final -j 4
(cd build-final && ctest --output-on-failure)
./build-final/test_final heap_
./build-final/test_final lru_
./build-final/test_final bst_
./build-final/test_final ctx_
./build-final/test_final pol_
./build-final/test_final graph_
./build-final/test_final index_
```

The `p3_hidden` target runs our retained 31-test P3 suite; despite its supplied
CMake name, these are our earlier tests, not instructor hidden tests.
All required implementations are now present. The sections below record each
checkpoint; earlier failure counts describe those stages, not the current
state. No tests are disabled or expected outputs regenerated.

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

## Parts 5 and 6 checkpoint

Context selection uses MinHeap pairs of (drop rank, message index). It removes
tool results first, then assistant replies, then user messages, oldest first
within each role. System, pinned, and recent messages are protected. Kept
messages stay in their original order, and the full conversation is retained.
If protected messages exceed the budget, over_budget reports that condition.
The harness flag --context-budget 0 disables trimming; a direct select_context
call with budget 0 still applies a zero-token budget.

The policies check exact program names, forbidden command-line substrings,
confirmation requirements, and a sliding window of allowed requests.
PolicyChain stops on the first Deny, otherwise preserves the first Ask,
otherwise allows. An empty chain denies. Commands remain simulated.

Four context tests and eight policy tests pass, including 500 random context
cases, all 27 three-policy combinations, nested chains, bounded timestamp
storage, model-view trimming, confirmation, and audit-file checks.
The full checkpoint is 35/37 final cases and 9/11 CLI sessions, with all
54 earlier regression cases passing. memory_demo and policy_demo pass.
Only graph/index tests and skills/context demos remain failing: the context
demo requires skill loading, which depends on the unfinished graph.
The Linux build uses warnings as errors and ASan/UBSan; no warnings or
sanitizer errors were reported.

## Parts 7 and 8 checkpoint

DepGraph stores requirements and reverse edges. Three-color DFS produces
dependency-first load order and exact cycle/missing-node errors. BFS follows
reverse edges, sorting each distance level alphabetically and excluding the
starting node even in a cycle.

SkillIndex stores one posting per distinct document word. Queries count
distinct matching words and rank with top_k: higher scores first, then smaller
document ids. Search only visits query posting lists rather than every document.

All 45 final tests, 54 earlier regression cases, and 11 CLI sessions pass under
ASan/UBSan with warnings treated as errors. Graph coverage includes exact error
messages, diamonds, 50 random DAGs, and a 5,000-node chain. Index tests compare
50 queries on 3,000 generated documents against linear_search. Catalog tests
check dependency order, lazy body reads, cache hits, and eviction/reloading.
The skills and context demos now pass. Benchmark measurements and the final
documentation/submission review remain scheduled for parts 9-11.

## Parts 9 and 10 checkpoint

Required benchmark tests now print heap/sort times, ordered/shuffled BST
heights, and index/linear query times. See docs/measurements-final.md for
the measured values, dataset details, build flags, and reproduction commands.
The 1,000-node BST heights were 1,000 ordered and 25 shuffled.

A fresh Linux Debug build passes 48 final tests, 54 earlier cases, and all
11 CLI sessions with warnings as errors and ASan/UBSan. Context trimming also
preserves the saved transcript byte-for-byte. The implementation and
provided-file audit are recorded in docs/validation-final.md.
Part 11 (final documentation and submission packaging) remains.
