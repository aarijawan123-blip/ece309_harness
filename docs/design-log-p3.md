# Project 3 Design Log

**P2 code used:** our own Conversation and SentinelScanner, with
USE_P2_REFERENCE=OFF. **Tools used:** Codex assisted with specification review,
implementation, tests, and documentation. GCC 15.2 and CMake built the program
in WSL Ubuntu; AddressSanitizer and UndefinedBehaviorSanitizer checked runtime
behavior. The implementation was developed and committed in separate parts.

## Hash table

The registry uses separate chaining: a vector of linked lists, each containing
entries with a name and a unique_ptr<Tool>. Lookup hashes a name, selects one
bucket, and compares names in that list. Chaining keeps collision handling
simple and avoids the wraparound rules needed for linear probing. A threshold
of 1.0 is reasonable because chaining can store multiple entries per bucket
without needing an empty slot to terminate a search.

The hash follows the FNV-1a-style example in Appendix A, including its supplied
starting constant. Every byte is XORed into an unsigned 64-bit value, which is
then multiplied by the prime. The function returns the full hash; the caller
reduces it modulo the bucket count. Unlike adding characters together, this
calculation accounts for their order.

The table starts with 16 buckets and doubles before inserting a new name when
the current table has reached load 1.0. Rehashing recomputes every entry's
bucket using the new count. Null and duplicate registrations are rejected
before resizing. With well-distributed hashes and bounded-length names,
ordinary insertion is expected O(1). A resize costs O(n), but doubling provides
room for many insertions before another resize. Spreading those resize costs
across insertions gives amortized expected O(1). Hashing a name of length k
still costs O(k), and severe collisions can make lookup linear.

For tool_0 through tool_9999, the measured results were:

| Measurement | Registry hash | Weak hash s[0] + s.size() |
|---|---:|---:|
| Buckets | 16,384 | 16,384 |
| Load factor | 0.610352 | 0.610352 |
| Longest chain | 6 | 9,000 |

The weak hash places all four-digit suffixes together because their first
character and length match. Increasing capacity cannot fix that distribution.
The tests also check at least 9,990 distinct full hashes among these names.

## Pointer stability

Each tool is allocated separately and owned by one unique_ptr. Resizing first
allocates the new bucket vector, then list::splice transfers existing nodes.
Neither the tool nor its owning entry needs to be copied. A pointer returned
by find therefore keeps its address through later resizes. The scale test
checks all saved addresses. Duplicate registration destroys the new tool while
retaining the original; destroying the registry destroys all remaining tools.

## Calculator trace

The evaluator keeps values and operators on separate stacks. For
2 * (3 + 4) - 5, reading 2 pushes [2] onto values. Reading * pushes [*] onto
operators. Reading ( changes operators to [*, (]. Reading 3 changes values
to [2, 3]; reading + changes operators to [*, (, +]. Reading 4 leaves values
[2, 3, 4]. At ), applying + replaces 3 and 4 with 7, and the opening
parenthesis is removed. The stacks are now [2, 7] and [*].

When - arrives, the pending multiplication has higher precedence, so it
produces [14] before - is pushed. Reading 5 gives [14, 5]. At the end,
subtraction leaves [9]. Applying equal-precedence operators immediately also
makes subtraction and division run left to right. Loops handle nested groups
without recursive calls; tests cover 5,000 parentheses and 20,000 terms.

## Errors as values

An invalid path or division by zero can be an ordinary result of a model's
request. Returning false with an explanation lets the provided tool turn that
failure into a ToolResult the model can read and respond to. Throwing for each
such request would complicate the normal conversation flow. Programmer mistakes,
such as asking a JSON number for a string, are different: exceptions expose a
broken assumption. The dispatcher catches unexpected exceptions as a final
boundary. Workspace resolution only normalizes path text; the provided symlink
check runs separately before file access.

## Hindsight

For a larger registry, a vector inside each bucket would be worth comparing
with linked lists. Lists make node transfers straightforward, but each entry
needs a separate allocation. Contiguous bucket storage might improve cache
behavior. For this assignment, the current design is easy to explain and meets
the measured probe bound, so adding another representation would complicate
working code without demonstrated benefit.
