# Project 3 final verification

Final audit performed October 26, 2026. This completes part 8 after the final
part 7 documentation commit. No implementation changes were needed in this
audit. The tests run the same implementation completed in part 5.

## Build and tests

A fresh Linux build used GCC 15.2.0, our own P2 code, C++17, warnings as errors,
AddressSanitizer with leak detection, and UndefinedBehaviorSanitizer:

```bash
cmake -S . -B build-p3-final -DUSE_P2_REFERENCE=OFF \
  -DMH_WERROR=ON -DMH_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-p3-final -j 4
(cd build-p3-final && \
  ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --output-on-failure -V)
```

All four suites passed: 14 P2 tests, 31 student P3 tests, 9 provided tool-loop
tests, and 7 golden CLI sessions. There were zero compiler warnings, test
failures, or ASan/UBSan reports. The generated detailed log is
build-p3-final/Testing/Temporary/LastTest.log, excluded from version control.

## Specification audit

| Requirement | Evidence |
|---|---|
| Own P2 carried forward | All four container/scanner files match P2 commit 55ed0ab, accounting for source relocation. Reference mode is OFF. |
| Provided infrastructure preserved | 67 unchanged files compared with the starter ZIP; registry public declarations also match. |
| Required implementation scope | Only the registry representation/implementation, resolver, and evaluator were implemented; provided parsers and tool loop remain intact. |
| Allowed containers | No forbidden associative containers or regex in the four student implementation files. |
| Registry basics and ownership | Tests cover empty table, null rejection, duplicates preserving the original, destruction counts, missing names, and iteration once per entry. |
| Hash and resizing | All key bytes contribute; full hash returned before bucket reduction; 16 initial buckets, doubling before load exceeds 1. |
| Scale and stable pointers | All 10,000 names and saved pointers checked; load checked after each insertion; longest chain 6, below 64. |
| Alternative hash | Same 16,384 buckets and 0.610352 load; weak hash longest chain 9,000, printed alongside actual measurements. |
| Workspace | Every required table row tested for correct path or nonempty rejection reason; no filesystem calls in resolve; symlink checking remains provided. |
| Calculator | Two stacks and loops, precedence and left associativity, correct operand order, exact division-by-zero message, guarded stack accesses. |
| Calculator coverage | Every required expression plus additional expressions, invalid tokens, 20,000 terms, and 5,000 nested parentheses. |
| Integration | Tool/model rounds, limits, sentinel priority, malformed calls, all four tools, containment, sorted introspection, and P2 behavior tested. |
| Student test count | 31 mini_test cases with area prefixes; all five starter examples retained unchanged. |
| Design log | 715 whitespace-delimited words; own-P2 and AI disclosure at top, hash decisions, measurements, amortized cost, pointers, stack trace, errors, and hindsight. |
| README | Linux build/run/test commands, CLI flags, tool protocol, file layout, design overview, and submission instructions. |
| Repository URL | github.txt matches origin: https://github.com/aarijawan123-blip/ece309_harness |

The supplied model files retain five original trailing-whitespace lines;
these are not compiler warnings. Authored changes pass git diff --check.
Project 1 and archived Project 2 files are not CMake targets and do not
interfere with the Project 3 build. Historical development notes are preserved
in development-record-p3.md; design-log-p3.md is the final submission log.

## Packaging and submission

After committing this record, create the backup from the final commit:

```bash
git archive --format=zip --output=github.zip HEAD
```

The archive includes every tracked repository file, including earlier projects.
It omits .git internals, ignored binaries/build directories, temporary files,
and itself. Verify ZIP integrity and compare its file names and contents with
the committed Git tree. The ZIP is a separate submission artifact, intentionally
ignored by Git, so it cannot include itself recursively.

The remaining user actions are to push the final local commits, upload
`github.txt` and `github.zip` through the course portal, and prepare for the
oral check-in by reviewing the implementation and design log. The final
check-in and portal upload cannot be replaced by the automated tests.
