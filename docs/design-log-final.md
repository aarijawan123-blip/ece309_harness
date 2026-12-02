# Final Project Design Log
**AI usage:** AI was not used to write code, implement, test code, or any other way that is against the course syllabus for this final project.
**P2/P3 code:** Existing project implementations, with USE_P2_REFERENCE=OFF and USE_P3_REFERENCE=OFF.
**Build and measurement environment:** CMake, GCC 15.2.0, Ubuntu under WSL2, and an AMD Ryzen 7 5700. Debug checks used AddressSanitizer and UndefinedBehaviorSanitizer; measurements used a separate Release build.

## Architecture and development

The provided harness connects the data structures to memory, context selection, command policies, and skills. MemoryStore uses the BST for records and top_k for recall. SkillCatalog uses the dependency graph for loading order, the inverted index for searches, and the LRU for bodies. These interfaces stayed fixed, allowing each component to be implemented and checked separately.

Tests were added around each component before replacing its stub. Two test problems required corrections: a heap test held a reference through a temporary unique_ptr, causing a use-after-free, and a persistence test used temp.path instead of temp.path(). Keeping the popped pointer in a local variable and calling the helper method corrected those problems.

## LRU pointer changes

The cache combines a hash map with a manually linked list. Head is most recent; tail is least recent. For a get hit on middle node X, let P and N be its neighbors and H the old head. Unlink writes P->next=N and N->prev=P. Moving X forward writes X->prev=nullptr, X->next=H, H->prev=X, and head_=X. The hit counter increases without changing the number of entries.

For a new-key put into a full cache, the implementation first allocates and indexes the new node. It erases the victim's map entry before deletion. If the victim has a predecessor, unlink writes predecessor->next=nullptr; otherwise it writes head_=nullptr. It then writes tail_=victim->prev, deletes the victim, and increments evictions. Inserting the new node writes node->prev=nullptr and node->next=head_, then old head->prev=node if a head exists, or tail_=node otherwise, and finally head_=node. Thus capacity one is handled without leaving a dangling tail.

These operations use a constant number of pointer writes and expected O(1) hash operations. Updating an existing key changes its value and recency without eviction. Clear saves each next pointer before deletion and preserves statistics.

## Heap and context selection

MinHeap stores values in a vector and manually sifts them up or down using the supplied comparator. top_k maintains at most k candidates, with the worst retained value at the root. Each input needs a comparison and potentially O(log k) heap work, giving O(n log k) selection and O(k) extra storage; k=1 is linear and k=0 returns immediately. Popping and reversing the retained values produces largest-first output.

For 100,000 random values and k=10, five-run averages were 0.0946136 ms for top_k and 4.24278 ms for full sorting. The Release build used -O3 without sanitizers, seed 309, and steady_clock. Input generation, copying, and result comparisons were outside timing.

Context selection uses the heap to drop tools, then assistant replies, then user messages, oldest first within each role. System, pinned, and recent messages remain protected, even when their total exceeds the budget.

## BST behavior

Inserting ids 1 through 1000 produced height 1000. Inserting the same ids shuffled with seed 309 produced height 25. Ordered ids create a right-child chain, so worst-case find becomes O(n). Shuffling helps this example but provides no guaranteed balance; an AVL tree would maintain logarithmic height.

Removal handles leaves, one child, and two children. For two children, the successor record replaces the target, and the successor's right child replaces its old link. The count decreases once. In-order traversal returns ascending ids, and post-order cleanup frees children before parents.

## Graph traversal

DFS uses white for unvisited nodes, gray for nodes on the active path, and black for finished nodes. An edge to gray identifies a cycle; an edge to black is safe. In the diamond a>b, a>c, b>d, c>d, d finishes under b before c reaches it. A visited-only cycle check would incorrectly report that second visit as a cycle. Post-order output puts requirements before their users.

Reverse-edge BFS finds dependents by distance. Sorting each level gives alphabetical ties, while marking discovered nodes prevents duplicates and infinite traversal through cycles.

## Index measurements

Each distinct document word contributes one posting. Search scores only documents in query posting lists and uses top_k, breaking score ties by smaller document id. The corpus used 30 generated terms per document from a 200-term vocabulary, plus an id word. Both paths were warmed up; each result was checked against linear_search.

| Documents | Index ms/query | Linear ms/query |
|---:|---:|---:|
| 100 | 0.00236195 | 0.380053 |
| 1000 | 0.0173767 | 3.6155 |
| 5000 | 0.0726325 | 18.0698 |

These are averages over 20 two-word queries with k=10, excluding index construction. Linear search re-tokenizes every document; the index follows relevant postings. Both grow with this fixed-vocabulary corpus. Hardware, selectivity, and document length affect the ratios; reproduction details are in measurements-final.md.

## Threat model

The default chain blocks listed command substrings and programs outside its allowlist, asks before selected programs, and limits request frequency. Decisions are audited before simulated execution. It is not a secure execution sandbox: allowed interpreters such as python3 can express harmful operations without matching the blocked substrings. Confirmation cannot guarantee that a user understands a command, and the rate limit does not make an allowed command safe. This project executes no shell commands.

## Validation and reflection

The fresh Linux build passed 48 final tests, 54 earlier regression tests, and all 11 CLI sessions with warnings as errors and no sanitizer findings. Saved transcripts matched with context trimming enabled and disabled. Provided files and expected outputs remained unchanged.

In hindsight, balancing the memory tree would be the most useful design improvement because sequential memory ids naturally create its worst shape. The current implementation stays simple and demonstrates that limitation directly.
