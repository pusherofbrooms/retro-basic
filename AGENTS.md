# Project Instructions: retro-basic

C64-inspired BASIC interpreter in C. Preserve the classic BASIC feel while keeping behavior explicit, testable, and maintainable.

## Product Scope

- Dialect: pragmatic C64-style BASIC, not full system emulation.
- Program storage: plain-text, line-numbered source; no PRG/tokenized files.
- Variables: case-insensitive multi-letter names; `$` suffix means string.
- Numbers: C `float`; `int` and `size_t` for indices, sizes, line numbers, and screen coordinates.
- No hardware emulation: avoid `PEEK`, `POKE`, `SYS`, `WAIT`, etc.
- File commands operate on local plain-text BASIC files. LOAD replaces, MERGE inserts/replaces matching lines, and SAVE writes source text.
- Program source lines are limited to 255 characters.
- See `README.md` for examples and `MANUAL.md` for guided lessons.

## Current Feature Surface

Keep README examples and tests aligned when changing any of these areas:

- Program control: `RUN`, `CONT`, `LIST` (including ranges), `NEW`, `END`, `STOP`, `DELETE`, `FIND`, `RENUM`, `TRON`, `TROFF`.
- Flow: `IF/THEN/ELSE`, `GOTO`, `GOSUB`, `RETURN`, `ON ... GOTO/GOSUB`, `FOR/NEXT` with `STEP`.
- I/O: `PRINT` (including `TAB`/`SPC`), `INPUT` (optional prompt), `INKEY$()`, `GETKEY$()`.
- Data: `DATA`, `READ`, `RESTORE`.
- Variables/arrays: `LET` optional, implicit assignment, numeric/string `DIM` 1D/2D arrays; inclusive zero-based bounds.
- User functions/random control: `DEF FN...`, `RANDOMIZE`, `RND`.
- Files: `LOAD`, `MERGE`, `SAVE`.
- Screen commands: `CLS`, `LOCATE`, `COLOR`, `PRINT@`, `PLOT`, `LINE`.
- Numeric/string functions: keep parser, evaluator, and manual examples in sync.
- Expressions include comparisons and numeric boolean `NOT`, `AND`, `OR`.
- Colon-separated statements, `REM`, and apostrophe comments are supported.

## Implementation Guidelines

- Keep parsing/execution errors centralized and report program line numbers when available. `BASIC_ERROR_CONTEXT=1` enables token-column context.
- Preserve immediate mode and line-numbered program mode.
- `RUN` executes stored lines in ascending order and resets runtime state while keeping the program.
- `GOTO`/`GOSUB` jump by BASIC line number, not source array index.
- Prefer small, direct C changes over broad rewrites.
- Keep memory ownership obvious; free strings, arrays, runtime stacks, and loaded program state on replacement paths.
- Update `README.md`, `MANUAL.md`, or fixtures when visible behavior changes.

### Runtime Invariants

- Stored programs use a sorted dynamic array of source lines with cached tokens; expressions use recursive descent and statements are parsed on execution.
- Variables, arrays, and functions use growable tables. Reacquire entries by name after evaluation rather than retaining pointers across table growth.
- DIM checks allocation-size arithmetic and completes replacement allocation before publishing it; failures preserve an existing array.
- Checked integer conversion validates type, finiteness, and range before casting; accepted finite values truncate toward zero.
- User functions allow 64 active calls; recursive parser entries share a 512-entry budget. Both counters must unwind on errors.
- Accepted program edits, including accepted no-ops, invalidate CONT and clear FOR/GOSUB/DATA state. Failed unchanged edits preserve state; partially applied MERGE invalidates it.
- NEW/LOAD/MERGE/DELETE/RENUM/RUN/CONT are direct-mode-only statements; stored-program use reports `ILLEGAL DIRECT`.

## Source Layout and Terminal Behavior

- `src/main.c`: lifecycle and stdin REPL entry point; no file-argument CLI.
- `src/basic.h`: public opaque interpreter API.
- `src/basic.c`: state, storage, tokenizer, and shared helpers.
- `src/basic_parser.inc`, `src/basic_runtime.inc`: expressions/built-ins and runtime; included by `basic.c`, not compiled separately.
- `src/terminal.c`, `src/screen.c`: terminal input and rendering.
- `tests/cases/`, `tests/fixtures/`: golden input/output pairs and BASIC/file-I/O fixtures.
- Screen coordinates are 1-based (row, column); LINE endpoints must be inside the virtual 80-column, 25-row screen.
- ANSI-capable TTYs render drawing directly. Redirected/non-ANSI redraw is suppressed unless `BASIC_SCREEN_FALLBACK=1` enables `SCREEN <row> <text>` diffs.

## Build, Run, Test

Use the project targets:

- Build: `make build/basic`
- Run: `./build/basic` (exit with EOF)
- Tests: `scripts/run-tests.sh` or `make test`
- Lint: `make lint`
- Memory checks: `make test-mem` (Valgrind on Linux; explicitly skipped on Darwin)
- Nix development tools: `nix develop --command make test`
- Package: `nix build`, then `./result/bin/basic`

The build requires a C99 compiler, POSIX APIs, make, and the math library. The flake targets Linux/macOS on x86_64/aarch64. Tests additionally require Bash and Python 3.

The test suite includes golden REPL cases, seeded parser fuzzing, memory stress, and allocation-failure checks. `tests/allocation_fault.sh` builds/runs `tests/dim_fault.c` to exercise DIM and table-entry allocation recovery.

Before finishing code changes, run the relevant tests. For behavior changes, run `scripts/run-tests.sh`; run `make lint` and `make test-mem` when practical or when touching C ownership/control-flow code.

## TDD Expectations

- Follow red → green → refactor for behavior changes.
- Add or update a failing test first.
- Prefer high-value golden I/O tests, then add focused unit/regression coverage as needed.
- Cover errors such as undefined lines, type mismatch, syntax errors, and out-of-data cases.
- Do not update expected output to hide regressions.

## Nix Discipline

This machine uses Nix with flakes.

- Use `nix develop --command ...`, `nix run ...`, `nix shell ... --command ...`, or `nix build`.
- Do not use `nix-env`, `nix-shell`, `nix-channel`, `nix profile`, or global installs.
- No interactive shells/PTY assumptions.
- If dependencies change, update `flake.nix`/`flake.lock` declaratively.
