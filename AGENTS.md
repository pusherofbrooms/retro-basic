# Working on retro-basic

This is a C99 interpreter for a pragmatic C64-style dialect, not an emulator. Use [README.md](README.md) for syntax and examples and [MANUAL.md](MANUAL.md) for lessons. Don't infer missing behavior from the original C64: no hardware commands or tokenized PRG files. Keep changes local to the requested behavior.

## Reproduce and test

Run from the repository root. The executable reads a REPL session from stdin until EOF; it doesn't take a program path. Include `RUN` to execute numbered lines.

```sh
make build/basic
printf '10 PRINT 2+3\nRUN\n' | ./build/basic
```

For behavior changes, start with a failing regression, implement the fix, then refactor. Prefer a short REPL session that shows the bug and, for errors, what happens on the next command.

- Add `tests/cases/<name>.in` and `.out` **and register the pair in `tests/run.sh`** with `run_case` or `run_case_env`. Golden files aren't auto-discovered. Use `tests/fixtures/` for files read by BASIC commands.
- Run `./tests/run.sh` for the golden cases. Check the diff before changing expectations. Exercise both immediate and stored execution when applicable; they take different tokenization paths.
- Run `make test` before finishing behavior changes. It also runs seeded fuzz/stress tests and allocation-failure checks. `scripts/run-tests.sh` discovers executable `tests/*.sh` scripts. For allocation recovery, extend `tests/dim_fault.c` and run `./tests/allocation_fault.sh`.
- For C changes, especially ownership or control flow, run `make lint` and `make test-mem` when practical. The latter uses Valgrind on Linux; Darwin skips it. Report skips separately from passes.
- Update affected README examples and manual lessons. Check `manual_tutorial` and `manual_screen` in `tests/cases/` when changing examples.

Use the flake for missing tools: `nix develop --command make test` (substitute other targets as needed). Package with `nix build`; run `./result/bin/basic`. Keep dependency changes in `flake.nix` / `flake.lock`. No global installs, legacy Nix commands, or interactive shell assumptions.

## Where to change behavior

`src/main.c` owns lifecycle; `src/basic.h` exposes the opaque API. `src/basic.c` defines state, storage, tokenization and shared helpers. It **includes** both `.inc` files; don't compile them separately.

| Task | Start here | Check alongside it |
| --- | --- | --- |
| REPL or source edits | `basic_repl` in `src/basic_runtime.inc`, `program_set_line` in `src/basic.c` | Numbered lines store source and cached tokens together; statements are parsed at execution. Preserve the 255-character line limit. |
| Statement | `STATEMENT_DISPATCH_TABLE` and `handle_stmt_*` in `src/basic_runtime.inc` | Check `execute_statement` for implicit assignment and mode restrictions. Test `:` separators, `ELSE` boundaries and unexpected trailing tokens. |
| Built-in or operator | `BUILTIN_DESCRIPTORS`, `eval_builtin_*` and the recursive-descent chain from `parse_expression` in `src/basic_parser.inc` | Check arity, types and precedence. For identifier syntax, check `parse_identifier_value` against array and user-function calls. |
| Branch or line reference | `execute_goto` and `renum_rewrite_line_text` in `src/basic_runtime.inc` | Targets are BASIC line numbers, not array indices. Test missing targets and `RENUM` as well as execution. |
| Diagnostics | `runtime_error`, `runtime_error_at_token`, `print_error` in `src/basic.c` | Preserve program line numbers. Set `BASIC_ERROR_CONTEXT=1` for token columns. |
| Terminal or drawing | `src/terminal.c` and `src/screen.c` | Coordinates are 1-based (row, column); both `LINE` endpoints must fit 25 rows × 80 columns. Redirected/non-ANSI redraws are suppressed; set `BASIC_SCREEN_FALLBACK=1` for `SCREEN` diffs. |

## Invariants that cross function boundaries

### Program state

- `RUN` resets runtime state, keeps the program and executes in ascending line order. `NEW`, `LOAD`, `MERGE`, `DELETE`, `RENUM`, `RUN` and `CONT` in stored programs must report `ILLEGAL DIRECT`.
- `LOAD` replaces the program; `MERGE` inserts or replaces matching lines; `SAVE` writes plain source. An accepted edit **even if nothing changed** invalidates `CONT` and clears FOR/GOSUB/DATA state. A failed edit that changed nothing preserves state. A partially applied `MERGE` invalidates it. See `invalidate_program_state` and the `cont_*` cases.

### Evaluation and ownership

- Names are case-insensitive and multi-letter; `$` denotes strings. Variable, array and function tables grow. Evaluation can relocate entries: reacquire by name afterward instead of keeping pointers across evaluation. See `fn_variable_growth`.
- BASIC numbers are `float`. Use `value_to_int` or `number_to_int` for integer contexts: validate type, finiteness and range before truncating toward zero. Use `int` / `size_t` for coordinates, line numbers, indices and sizes.
- `DIM` bounds are inclusive and zero-based in both dimensions. Check allocation arithmetic and finish allocating the replacement before publishing it. Failure must leave the old array usable. Free owned strings, arrays, stacks and program data on replacement paths.
- User functions allow 64 active calls. Recursive parser entries share a separate 512-entry budget. Unwind both counters on errors as well as success.
