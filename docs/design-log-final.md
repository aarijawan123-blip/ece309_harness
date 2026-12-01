# Final Project Design Log — in progress

**P2/P3 code used:** our existing implementations; both reference options OFF.
**Build and test tools:** GCC/CMake and ASan/UBSan ran in WSL Linux.

## Part 1

Imported the final starter, preserving all eight required P2/P3 implementation
files. New provided Message, Tool, harness, tool registration, and main files
replace the P3 infrastructure. Kept the earlier P3 test suite for regression
coverage and archived its README. The active checkout is under
309/ece309_harness; its GitHub remote is unchanged.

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

## Part 3

The six LRU tests first failed against the starter, then all passed after
implementation. GCC with warnings as errors reported no warnings; ASan/UBSan
reported no errors. No implementation fixes were needed after that run.

On a middle-node get hit, unlink writes prev->next and next->prev to bypass
the node. Push-front sets node->prev to null, node->next to the old head,
old head->prev to node, and head_ to node. A tail eviction moves tail_ to
victim->prev and sets the new tail's next to null; with one node it also
sets head_ to null. The map entry is erased before the victim is deleted.
The new node gets null prev and the old head as next; the old head's prev
(or tail_ for an empty list) and head_ then point to it. These are constant
pointer changes plus expected O(1) hash operations. New-node allocation and
map insertion happen before eviction so allocation failure keeps old entries;
a failed map insertion deletes the unattached node. Clear saves next before
deleting each node and keeps the statistics.

## Part 4

MemoryIndex stores records in an unbalanced BST. Iterative insert/find/remove
follow smaller ids left and larger ids right. A pointer to the parent link
also handles replacing the root. Two-child removal moves the successor record
into the target, replaces the successor link with its right child, and deletes
the successor. Count changes once. Recursive helpers handle sorted traversal,
height, and post-order cleanup; clear resets the root and count.

The new persistence test initially failed to compile because it used temp.path
instead of the helper's temp.path() method. Correcting both calls fixed the
compiler errors. All seven BST tests then failed against the starter, and all
passed after implementation. Coverage includes 6,000 random operations checked
against a map, deletion cases, and a 5,000-node sequential tree. That tree has
height 5,000: ordered ids form a right chain, so find takes O(n) in the worst
case. An AVL tree could keep height logarithmic. The required printed comparison
for 1,000 ordered/shuffled ids remains part of the measurement checkpoint.

The complete checkpoint passed 23/28 final cases, all 54 earlier cases, and
8/11 CLI sessions including memory_demo. Remaining failures are the unchanged
context, policy, graph, and index stubs. No expected output was changed and no
tests were disabled. The final build had no compiler warnings or sanitizer
findings. Git reported normal CRLF-to-LF normalization notices.

## Part 5

Context selection sums the token counts and keeps a boolean for each message.
Only unprotected messages enter the heap, keyed by drop rank and index.
Popping the heap drops tools before assistant replies before user messages,
with the oldest first within a rank. A final pass collects retained indices
in conversation order. The recent-message cutoff checks the size before
subtracting, so a large keep_recent cannot wrap around. Protected items remain
even when they exceed the budget. Runtime is O(n log n), with O(n) storage.

Three tests initially failed against the context stub. All passed after the
implementation, including 500 seeded cases checked against a sorted reference.
An additional harness test confirms the model receives trimmed input while
the full conversation keeps earlier messages. Budget 0 disables trimming in
the harness, but means zero tokens when calling select_context directly.

## Part 6

Allowlist and confirmation policies use exact set membership. Pattern matching
checks non-empty substrings of the whole command line. Rate limiting removes
expired timestamps from a queue before checking capacity, then records only
requests it allows. A timestamp exactly one window old is expired. Denied
requests do not increase queue storage, which stays O(max_commands).

PolicyChain owns its children with unique_ptr. It returns a Deny immediately,
retains the first Ask while continuing evaluation, and returns a chain Allow
only if every child allows. Nested decisions retain the leaf's reason and
policy name. Empty chains deny and null children are rejected.

Seven policy tests failed against the stubs, then passed after implementation.
A further integration test checks confirmation acceptance/rejection, a missing
confirmer, simulated output, and persisted audit decisions. The tests cover
all 27 three-policy combinations and confirm later children are skipped after
Deny. No compiler or sanitizer errors were encountered in these two parts.
The complete checkpoint passed 35/37 final cases, all 54 earlier regression
cases, and 9/11 CLI sessions. The two unfinished graph/index cases and the
skills/context demos still fail; context_demo needs the unfinished skill loader.
No expected output was changed and no tests were disabled. Build and test
output is recorded in the ignored build-final/parts56-tests.log.

## Part 7

DepGraph stores forward requirements in insertion order and reverse edges for
dependents. Duplicate nodes and edges are rejected. A missing target is allowed
when adding an edge, then reported when traversed. DFS marks each node gray on
entry and black after its requirements finish, appending it in post-order.
A path vector supplies the exact cycle message. White nodes are unvisited;
black nodes are skipped. In the diamond a>b, a>c, b>d, c>d, d is already black
when c reaches it, so the second visit is not a cycle. A visited-only check
would confuse that finished node with a gray ancestor.

Dependents uses BFS levels over reverse edges. Each node is marked seen when
discovered, and each level is sorted by name before being appended. Marking
the starting node seen excludes it even with cycles. DFS is O(V+E) apart from
constructing an error message; BFS traverses reachable edges and sorts the
levels for the required output order.

Six graph tests failed against the stub and passed after implementation.
Coverage includes self/three-node/non-root cycles, the first missing dependency,
finished branches absent from cycle messages, a diamond, 50 random DAGs, and
a 5,000-node chain under sanitizers.

## Part 8

SkillIndex adds each distinct word once per document using unique_tokens.
Search walks only query-word postings, accumulates document scores, and passes
(score, id) pairs to top_k. Its comparator treats lower scores as worse and,
for equal scores, larger ids as worse. This preserves the required ranking
without sorting every match. Repeated query words count once. Empty queries,
missing terms, and k=0 return no results.

Three index tests failed against the stub. After implementation, those tests
and a new catalog integration test passed. Fifty queries on 3,000 generated
documents matched the provided linear search, including k larger than the
collection. Sparse ids, repeated words, ties, and empty inputs are covered.
The catalog test changes a body after scanning to verify lazy loading, then
changes it again to verify cached reuse; a one-entry cache verifies eviction
and rereading.

The full Linux checkpoint passed all 45 final cases, 54 earlier regression
cases, and 11 CLI sessions. No compiler warnings or sanitizer findings occurred,
and no implementation fixes were needed after the initial passing runs.
No provided golden outputs were changed. Results are recorded in the ignored
build-final/parts78-tests.log. Timings remain part 9; these correctness runs
are not benchmark measurements. The growing checkpoint notes will be condensed
to the required final log length in part 11.

## Part 9

Added three measurement tests with fixed seed 309 and steady_clock timing.
Correctness checks consume each result outside the timed interval. An optimized
GCC 15.2.0 Release build without sanitizers measured top_k at 0.0946136 ms and
full sort at 4.24278 ms for 100,000 values, k=10, averaged over five runs.
The ordered and shuffled 1,000-id trees had heights 1,000 and 25.

Average query times over 20 two-word queries (index versus linear, milliseconds):

| Documents | Index | Linear |
|---:|---:|---:|
| 100 | 0.00236195 | 0.380053 |
| 1000 | 0.0173767 | 3.6155 |
| 5000 | 0.0726325 | 18.0698 |

Index search avoids re-tokenizing all documents. These ratios depend on the
generated corpus and do not predict every workload. The first measurement
ran during another build; the recorded final run was repeated after all build
work finished. Dataset and environment details are in measurements-final.md.
No production optimization was attempted and no compiler/test failures occurred.

## Part 10

A fresh Debug Linux build with warnings as errors passed all 48 final tests,
54 earlier regression cases, and 11 CLI sessions under ASan/UBSan with leak
detection. A separate CLI check saved context_demo with trimming enabled and
disabled; both 11-message transcripts matched byte-for-byte, while the budgeted
model views were smaller. All 110 provided files outside permitted edit areas
matched the starter after line-ending normalization. No forbidden shortcuts,
disabled tests, changed golden outputs, compiler warnings, or sanitizer
findings were found. Detailed evidence is in validation-final.md. No production
code changes were needed. Final log editing and packaging remain part 11.
