# C64-Inspired BASIC Interpreter

A little BASIC, a lot of nostalgia: this is a pragmatic, C64-inspired interpreter written in C99. It supports immediate commands, line-numbered programs, classic control flow, plain-text program files, and terminal-based screen drawing.

It is a BASIC dialect, not a C64 emulator: there is no tokenized PRG storage or hardware access (`PEEK`, `POKE`, `SYS`, `WAIT`).

Want a kid-friendly, C64-manual-style walkthrough? See [`MANUAL.md`](MANUAL.md).

## Build

Requires `make` and a C99 compiler with POSIX APIs and the math library. The Nix flake packages Linux and macOS builds for x86_64 and aarch64.

```sh
make build/basic
```

The binary will be at `build/basic`.

### Nix

```sh
nix develop --command make build/basic
```

Or build/package directly with:

```sh
nix build
./result/bin/basic
```

## Run

```sh
./build/basic
```

Enter commands at the prompt; exit with EOF (Ctrl-D on Unix terminals). The executable reads stdin and has no program-file command-line argument. To run a saved file, use `LOAD` followed by `RUN`.

### Example (interactive)

```
10 LET A = 2+3*4
20 PRINT A
30 FOR I = 1 TO 3
40 PRINT I;
50 NEXT I
60 PRINT ""
RUN
```

### Example (LOAD)

```
LOAD "tests/fixtures/sample.bas"
RUN
```

### Example (Screen Mode)

```
LOAD "tests/fixtures/screen_demo.bas"
RUN
```

The demo program uses `CLS`, `LOCATE`, `COLOR`, `PRINT@`, `PLOT`, `LINE`, and `GETKEY$`.

## Features (with short examples)

- Line-numbered program mode: `10 PRINT "HELLO"`
- Immediate mode: `PRINT 2+2`
- Assignment (`LET` optional): `LET A = 10` / `A = 10`
- PRINT with separators/helpers: `PRINT "A"; 1, 2`, `PRINT "A";TAB(10);"B"`, `PRINT "X";SPC(3);"Y"`
- INPUT: `INPUT NAME$` and prompt form `INPUT "NAME? "; NAME$`
- IF/THEN (line target): `IF A > 3 THEN 100`
- IF/THEN/ELSE: `IF A > 3 THEN PRINT "OK" ELSE PRINT "NO"`
- GOTO: `GOTO 200`
- GOSUB/RETURN: `GOSUB 900` / `RETURN`
- ON dispatch: `ON X GOTO 100,200` / `ON X GOSUB 500,600`
- User functions: `DEF FNX(A)=A*2 : PRINT FNX(5)`
- FOR/NEXT: `FOR I = 1 TO 3 : PRINT I : NEXT I`
- DATA/READ/RESTORE: `DATA 1, "HI" : READ A, B$ : RESTORE`
- Comments: `REM THIS IS A COMMENT` and `' SHORTHAND COMMENT`
- DIM arrays (1D/2D): `DIM A(10) : A(3) = 7`, `DIM M(2,3) : M(1,2)=42`
- Numeric/boolean expressions: `PRINT ABS(-2)`, `PRINT SQR(9)`, `PRINT NOT 0`, `PRINT 1 AND 0`, `PRINT 1 OR 0`
- Random control: `RANDOMIZE 42 : PRINT RND(1), RND(0), RND(-7)`
- String functions: `PRINT LEFT$("HELLO", 2)`, `PRINT LEN("HI")`
- Program control: `RUN`, `CONT`, `LIST`, `NEW`, `END`, `STOP`
- LIST ranges: `LIST 100-200`, `LIST 100-`, `LIST -200`
- Program editing helpers: `DELETE 100-200`, `FIND "PRINT"`, `RENUM`, `RENUM 100,5`
- Tracing: `TRON` / `TROFF`
- LOAD from file (replace current program): `LOAD "path/to/program.bas"`
- MERGE from file (insert/replace matching lines): `MERGE "path/to/program.bas"`
- SAVE to file: `SAVE "path/to/program.bas"`
- Key input functions: `INKEY$()` (non-blocking), `GETKEY$()` (blocking with line-input fallback)
- Screen commands: `CLS`, `LOCATE 5,10`, `COLOR 14,4`, `PRINT@ 3,2,"HI"`, `PLOT 10,20,"*"`, `LINE 2,2,2,20,"-"`

## Tests

```sh
make test
# Or: scripts/run-tests.sh
```

The suite builds the interpreter, checks golden REPL input/output cases, tests allocation-failure recovery, and runs seeded parser fuzzing and memory stress. It requires Bash and Python 3 in addition to the build tools. To use the reproducible development environment:

```sh
nix develop --command make test
```

Static analysis:

```sh
make lint
```

Valgrind memcheck path:

```sh
make test-mem
```

On macOS (Darwin), `make test-mem` is skipped with a message because this workflow does not support valgrind there.

## Project layout

- `src/basic.c`: interpreter state, storage, tokenizer, and shared helpers
- `src/basic_parser.inc`, `src/basic_runtime.inc`: expression parser and runtime, included by `basic.c`
- `src/terminal.c`, `src/screen.c`: terminal keyboard input and screen rendering
- `tests/cases/`, `tests/fixtures/`: golden tests and example BASIC programs
- [`MANUAL.md`](MANUAL.md): guided lessons and a command card
- [`AGENTS.md`](AGENTS.md): architecture and contributor workflow

## Notes

- Plain-text program files only (no tokenized storage).
- Variables are multi-letter and case-insensitive; `$` suffix denotes strings.
- Numbers use C `float`; strings are dynamically allocated.
- Arrays can hold numbers or strings and have one or two dimensions. Bounds are inclusive and zero-based: `DIM A(10)` allocates indices 0 through 10.
- `RUN` resets variables and arrays before execution (C64-style) while keeping the stored program.
- `STOP` allows resuming with `CONT`. Accepted program edits invalidate continuation and clear saved loop/subroutine/DATA state; use `RUN` to restart. Failed edits that leave the program unchanged preserve continuation.
- `NEW`, `LOAD`, `MERGE`, `DELETE`, `RENUM`, `RUN`, and `CONT` are direct-mode commands: using them inside a stored program reports `ILLEGAL DIRECT`.
- Integer arguments truncate toward zero after type, finiteness, and range checks. Invalid numeric ranges report `ILLEGAL QUANTITY`.
- User functions are limited to 64 active calls; a shared expression-depth limit also bounds nested parsing.
- Screen coordinates are 1-based integers: row 1, column 1 is top-left. `LINE` requires both endpoints within the 80-column, 25-row screen.
- Program source line length limit: 255 characters per line.
- Optional error context: set `BASIC_ERROR_CONTEXT=1` to append token column info (for example, `SYNTAX ERROR IN 100 AT COLUMN 9`).
- Screen output modes:
  - ANSI-capable TTY: cursor/color drawing is rendered directly.
  - Non-ANSI or redirected output: screen redraw is suppressed by default.
  - Optional fallback: set `BASIC_SCREEN_FALLBACK=1` to emit row diffs as `SCREEN <row> <text>`.
