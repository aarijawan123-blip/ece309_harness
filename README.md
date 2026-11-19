# ECE 309 Final Project

This C++17 harness adds memory, context selection, simulated command policies,
and skill loading to Project 3. Development follows the eleven parts in
`tasks/todo.md`. Part 1 imports the final starter and retains our eight P2/P3
implementation files. Both instructor-reference options are OFF.

## Linux / WSL build

```bash
cmake -S . -B build-final -DUSE_P2_REFERENCE=OFF -DUSE_P3_REFERENCE=OFF -DMH_WERROR=ON -DMH_SANITIZE=ON
cmake --build build-final -j 4
(cd build-final && ctest -R 'p2_regression|p3_tool_loop|p3_hidden' --output-on-failure)
./build-final/test_final heap_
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

AI use is recorded accurately in `docs/design-log-final.md`. The assignment
restricts AI-generated graded structures; disclosure alone does not waive that
restriction. Commands requested through run_command are simulated by the
provided code, not executed.
