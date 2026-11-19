# ECE 309 MiniHarness — Project 3

Project 3 extends the C++17 conversation harness with a hash-table tool
registry, workspace path checks, and a two-stack calculator evaluator. The
provided harness executes model tool calls and sends their results back to the
model. Scripted and replay clients run locally; no real LLM API is required.

## Build on Linux / WSL

```bash
cmake -S . -B build-p3 -DUSE_P2_REFERENCE=OFF -DMH_WERROR=ON -DMH_SANITIZE=ON
cmake --build build-p3 -j 4
```

This uses our P2 code, C++17, -Wall -Wextra -Wpedantic -Werror, AddressSanitizer,
and UndefinedBehaviorSanitizer. Use a fresh build-p3 directory rather than an
old Project 2 build cache.

Run individual test areas:

```bash
(cd build-p3 && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./test_p2)
(cd build-p3 && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./test_p3 reg_)
(cd build-p3 && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./test_p3 ws_)
(cd build-p3 && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./test_p3 calc_)
(cd build-p3 && ./test_loop =loop_escape_attempt_is_an_error_not_a_crash)
./build-p3/miniharness --tools
./build-p3/miniharness --no-tools --script scripts/greeting.script
```

The registry tests print the 10,000-tool measurements and weak-hash comparison.
The complete run passes 14 P2 tests, 31 P3 tests (13 registry, 11 workspace,
7 calculator), 9 tool-loop tests, and 7 golden CLI sessions. No compiler
warnings or ASan/UBSan findings were reported.

To run all suites together:

```bash
(cd build-p3 && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --output-on-failure)
```

See [the part 6 verification record](docs/integration-p3.md) for the fresh-build
command, coverage, and results.

## Run and available options

Run commands from the repository root so relative script paths work:

```bash
./build-p3/miniharness --tools
./build-p3/miniharness --script scripts/tools_demo.script
./build-p3/miniharness --no-tools --script scripts/greeting.script
./build-p3/miniharness --script scripts/tools_demo.script --save transcript.txt
./build-p3/miniharness --replay transcript.txt
```

For the tools demo, enter `show my todo`, `what is (12+30)*2/7`,
`save a summary`, and `bye` at successive prompts. The script controls the
responses; it is not a general natural-language model. The demo writes
`workspace/notes/summary.txt`. End input with Ctrl+D on Linux, or let the
script's stop sentinel end the conversation.

| Option | Purpose |
|---|---|
| `--script FILE` | Scripted replies; default is `scripts/greeting.script` |
| `--replay FILE` | Replay a saved transcript |
| `--save FILE` | Save the conversation after it ends |
| `--max-turns N` | Set the user-turn limit |
| `--max-tool-steps N` | Limit tool rounds per user turn; default 8 |
| `--workspace DIR` | File-tool root; default `./workspace` |
| `--tools` | Print sorted tool names, descriptions, and schemas, then exit |
| `--no-tools` | Run with Project 2 behavior |

The model invokes tools through a JSON block, for example:

```text
<|tool_call|>{"id":"c1","name":"calculator","arguments":{"expression":"(2+3)*4"}}<|/tool_call|>
```

The provided dispatcher handles parsing and records the result as a Tool
message. The model is called again without another user turn. A plain reply
returns control to the user; the stop sentinel takes priority over tool calls.

| Tool | Arguments |
|---|---|
| `read_file` | `path`, optional `max_bytes` (up to the 64 KiB context limit) |
| `write_file` | `path`, `content`, optional `append` |
| `list_dir` | optional `path` (default `.`), optional `recursive` |
| `calculator` | `expression`, with numbers, `+ - * /`, and parentheses |

Conversation storage retains messages, including tool results, for the
session. Project 1's five-turn window is not a Project 3 requirement.

## Layout

- `include/core/`, `src/core/`: our P2 container/scanner; provided P3 Message.
- `include/tools/`, `src/tools/`: registry, workspace, calculator, and built-in tools.
- `include/harness/`, `src/harness/`: provided harness, dispatcher, transcripts.
- `include/model/`, `src/model/`, `include/json/`, `src/json/`: provided clients and JSON.
- `tests/p2/`: provided P3 regression suite for P2 behavior.
- `tests/p3/`: student unit tests and provided tool-loop tests.
- `tests/e2e/`: provided CLI inputs, expected output, and isolated test workspace.
- `reference/p2/`: instructor fallback, not used in our build.
- `scripts/`, `workspace/`: provided demonstrations and sample files.
- `P3_spec.md`: attached assignment specification.
- `docs/design-log-p3.md`: final design explanation, measurements, and calculator trace.

## Registry design

The registry owns tools with unique_ptr. A vector of linked lists provides
separate chaining: hash the full name, choose a bucket, then compare names in
that bucket. It starts with 16 buckets and doubles before an insertion would
exceed a load factor of 1. Resizing transfers list nodes; Tool objects keep their
addresses. Null and duplicate registrations return false, and a duplicate's new
tool is destroyed while the original remains registered.

## Workspace path checks

File paths are relative to the workspace. The resolver rejects empty paths,
NUL bytes, absolute/rooted paths, and normalized paths beginning with `..`.
It accepts `a/../b` as `b`, `a/..` as the workspace root, and ordinary names such
as `my..notes.txt`. New paths can resolve even when their directories do not
exist: normalization only examines text. The provided file tools then perform
the separate symlink check before accessing the filesystem.

## Calculator

The provided tokenizer reads numbers and operators. Our evaluator uses one
stack for values and another for operators. Multiplication and division have
higher precedence; equal-precedence operations run left to right. Parentheses
are handled with loops, so deeply nested expressions do not require recursion.
Negative numbers are handled by the tokenizer. Division by zero returns an
error to the model. Calculator tests include the required examples, malformed
token lists, 20,000 terms, and 5,000 nested parentheses.

## Earlier projects

Project 1 files remain at the root and are not part of the CMake build. The
previous Project 2 README is archived in `docs/project2-readme.md`; its paths and
commands describe the old layout. Old P2 tests are preserved in `tests/p2_legacy/`
and are not current CMake targets. The existing P2 documentation is historical.
The P3 starter README is preserved in `docs/p3-starter-README.md`.

## Submission

`github.txt` contains the actual repository URL. `github.zip` is a source backup
of the final committed repository, including earlier project files. Git
metadata, build outputs, temporary files, and the archive itself are excluded.
Regenerate it after any later edits have been committed:

```bash
git archive --format=zip --output=github.zip HEAD
```

The ZIP is intentionally ignored by Git and is uploaded separately to the
course portal along with `github.txt`. Push local commits before submitting:

```bash
git push origin main
```

See `docs/final-verification-p3.md` for the final specification audit.
Review the code and design log before the oral check-in so you can explain
the hash table, pointer ownership, path checks, and calculator stacks.
