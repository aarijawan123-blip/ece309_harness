# Final project measurements

Measured December 1, 2026 on an AMD Ryzen 7 5700, Ubuntu in WSL2
(x86_64, kernel 6.18.33.2-microsoft-standard-WSL2), GCC 15.2.0.
C++17 Release build: -O3 -DNDEBUG, warnings as errors, sanitizers OFF.
Correctness and memory checks used a separate Debug ASan/UBSan build.

## Method

All three measurements are tests in tests/final/test_final.cpp and use seed 309.
Durations use std::chrono::steady_clock. Setup, data copying, printing, and
correctness comparisons are outside timed intervals. Results are consumed by
checks, so the measured work cannot be discarded as unused. Timings are
observations from this machine, not pass/fail thresholds.

Heap: 100,000 mt19937 values, k=10, five runs over the same input. The table
reports the arithmetic mean per run. Sorting uses descending order so its
first ten values match top_k exactly.

BST: insert ids 1 through 1000 in order, then into a second tree after
std::shuffle with seed 309. Verify every id is searchable in both trees.

Index: generate 100, 1000, and 5000 documents. Each has its unique skill id word
and 30 randomly selected words from term0 through term199. Reset the generator
to seed 309 for each size. Build the index before measuring. Warm up both
search paths, then time the same 20 two-word queries (termq and term(q+50)),
k=10. Compare every result against linear_search. Report average milliseconds
per query, including result construction but excluding index construction.
The final measurement run occurred after both builds and their test work
finished, to avoid competing with compilation.

## Results

| Heap method | Mean milliseconds |
|---|---:|
| top_k, k=10 | 0.0946136 |
| Full sort | 4.24278 |

The heap was about 44.8 times faster on this input. It maintains at most k
candidates, giving O(n log k) time and O(k) extra storage, instead of sorting
all n values in O(n log n).

| BST insertion order | Height |
|---|---:|
| Ordered | 1000 |
| Shuffled | 25 |

Sequential ids produce a right chain, making worst-case find O(n). Shuffling
improves this measured shape but does not guarantee logarithmic height.
An AVL tree would provide that guarantee; balancing is not implemented.

| Documents | Index ms/query | Linear ms/query | Approximate speedup |
|---:|---:|---:|---:|
| 100 | 0.00236195 | 0.380053 | 161x |
| 1000 | 0.0173767 | 3.6155 | 208x |
| 5000 | 0.0726325 | 18.0698 | 249x |

Linear search re-tokenizes every document. The index visits only postings for
the query terms, then selects top matches with the heap. Both times grow here
because the vocabulary stays fixed as the collection grows. Results depend on
query selectivity, document length, hardware, and build flags; these ratios
are not universal. No implementation optimization was needed or attempted.

## Reproduce on Linux/WSL

Run from the repository root:

~~~bash
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DMH_SANITIZE=OFF -DMH_WERROR=ON -DUSE_P2_REFERENCE=OFF -DUSE_P3_REFERENCE=OFF
cmake --build build-bench -j 4
./build-bench/test_final =heap_measure_top_k_vs_sort
./build-bench/test_final =bst_measure_ordered_and_shuffled_heights
./build-bench/test_final =index_measure_search_vs_linear
~~~

Raw local output is in build-bench/measurements.log (ignored build directory).
The same tests run with the full suite, but sanitizer timings should not be
compared with the optimized timings above.
