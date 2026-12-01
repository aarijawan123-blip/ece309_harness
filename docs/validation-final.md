# Part 10 integration checkpoint

Verified December 1, 2026. This records technical validation through part 10;
final documentation and submission packaging remain part 11.

## Fresh Linux build and test results

Configured a new build-integration directory using our P2/P3 implementations,
C++17 Debug, -Wall -Wextra -Wpedantic -Werror, ASan, and UBSan.
No compiler warnings or errors occurred. Leak detection was enabled and UBSan
was configured to stop on errors. No sanitizer findings occurred.

| Suite | Result |
|---|---:|
| P2 regression | 14/14 |
| P3 tool loop | 9/9 |
| Retained P3 suite (target named p3_hidden) | 31/31 |
| Final project | 48/48 |
| CLI sessions | 11/11 |

All five CTest entries passed. The p3_hidden target contains our earlier tests,
not instructor hidden tests. No instructor hidden tests were available.

~~~bash
cmake -S . -B build-integration -DCMAKE_BUILD_TYPE=Debug -DMH_SANITIZE=ON -DMH_WERROR=ON -DUSE_P2_REFERENCE=OFF -DUSE_P3_REFERENCE=OFF
cmake --build build-integration -j 4
(cd build-integration && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --output-on-failure)
~~~

Logs: build-integration/build.log, tests.log, and
Testing/Temporary/LastTest.log (all in an ignored build directory).

## Review against the specification

- Heap: manual sift operations and comparator-based top_k; empty exceptions,
  duplicates, comparator variants, random reference checks, and printed timing.
- LRU: hand-written doubly linked nodes with expected constant-time hash lookup;
  recency, updates, capacity 0/1, erase positions, statistics, cleanup, and
  20,000 operations against a reference model.
- BST: pointer nodes, duplicate rejection, all removal cases including roots
  and a successor with a right child, in-order traversal, shape height,
  6,000 reference-model operations, 5,000 sequential ids, and printed heights.
- Context: own heap chooses drops by rank and age; protected messages survive;
  500 random comparisons, zero-budget edges, and model-view integration.
- Policies: all four policies, boundary expiry, bounded queue storage, all 27
  three-child combinations, first Ask, first Deny, short-circuiting, nested
  chains, confirmation, and audit records. Commands remain simulated.
- Graph: manual three-color DFS and level-wise BFS; exact error messages,
  diamonds, missing targets, cycles, nearest/name ordering, random DAGs,
  and a 5,000-node chain.
- Index: unique postings, query deduplication, heap ranking and id ties,
  3,000-document linear-reference checks, printed query timings at all sizes.
- Catalog: lazy body loading, dependency order, cache reuse, eviction/reload.
- All seven older CLI sessions and all four final demos pass unchanged.

Compared files against Final_starter.zip: all 110 provided files outside the
permitted edit areas matched after line-ending normalization, with none
missing. Checked restricted implementation files for forbidden library calls
and container headers, excluding comments; no violations found. Manual review
also confirmed that vectors do not replace the LRU list or BST records and
that DFS/BFS use no graph library. Public interfaces remain unchanged.
No tests or golden outputs were disabled, weakened, or regenerated.

## Saved transcript check

Ran context_demo twice with --save, once with --context-budget 1450
--keep-recent 2 and once with --context-budget 0. cmp confirmed both saved
transcripts were byte-identical and contained 11 messages. The budgeted run
reported model views of 5/6, 7/8, and 7/10 messages, confirming the saved
conversation remains complete while model input is trimmed.

## Remaining work

Part 11 must condense the design log to 700-1000 words, finish the README and
submission review, and regenerate the ZIP to match the published repository.
The unbalanced BST and recursive traversals retain their documented worst-case
limits; tests cover the specified 5,000-node inputs, not unlimited depth.
