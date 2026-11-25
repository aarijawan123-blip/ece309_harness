# Final project parts

Each part is a separate commit. Tests are added alongside implementation.

- [x] 1. Starter migration: build with our eight P2/P3 files; earlier regression suites pass.
- [x] 2. MinHeap/top_k: comparator-based ordering, exceptions, edge cases, random reference checks pass.
- [x] 3. LRU: correct pointer updates, recency, capacity edges, statistics; sanitizer-clean tests.
- [ ] 4. Memory BST: insertion, search, three deletion cases, traversal, height; memory demo passes.
- [ ] 5. Context: heap-based dropping; protected messages retained and over-budget reported correctly.
- [ ] 6. Policies: allow/ask/deny, sliding-window queue, nested chain and short-circuit tests.
- [ ] 7. Graph: DFS dependency order/exact errors; BFS dependents ordered by distance and name.
- [ ] 8. Skill index: postings and top_k ranking match linear search; skill demos pass.
- [ ] 9. Measurements: heap versus sort, BST heights, index versus scan recorded from real runs.
- [ ] 10. Integration: 20+ final tests, all 11 CLI sessions, warning-free Linux sanitizer build.
- [ ] 11. Documentation/submission: final 700–1,000-word log, audit, matching GitHub and ZIP.

Dependencies: 5 and 8 use 2; memory uses 2 and 4; skill loading uses 3, 7, 8.
Part 9 measures completed structures; parts 10 and 11 verify the whole project.
