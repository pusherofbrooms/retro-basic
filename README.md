# Retro BASIC

A little C64-inspired BASIC for your terminal. Type a calculation and get an answer. Put a number in front of it and you've started a program.

**[Learn BASIC with The Little BASIC Book](MANUAL.md)** · [Look up a command](REFERENCE.md) · [See a complete game](tests/fixtures/moon_mouse.bas)

## Switch it on

From the project directory, run these two commands in your terminal. You'll need `make` and a C99 compiler with POSIX support and the math library.

```sh
make build/basic
./build/basic
```

Using Nix? Run `nix develop --command make build/basic` for the same build, or `nix build` and then `./result/bin/basic`. The flake supports Linux and macOS on x86_64 and aarch64.

**A blank line means BASIC is ready.** There's no startup message or prompt. Type this and press Enter:

```basic
FOR I=1 TO 3 : PRINT I : NEXT I
```

You should see:

```text
1
2
3
```

Now try a launch. Press Enter after each line. The numbered lines wait quietly in memory until you type `RUN`.

```basic
10 FOR N=3 TO 1 STEP -1
20 PRINT N;"...";
30 NEXT N
40 PRINT "LIFT OFF!"
RUN
```

```text
3...2...1...LIFT OFF!
```

Type `40 PRINT "BACK TO THE DRAWING BOARD!"` and `RUN` again. `LIST` shows what changed. `SAVE "launch.bas"` keeps a copy in the directory where you started BASIC. Choose a fresh name: `SAVE` overwrites files.

## Take a game for a spin

A mouse is missing on the moon. You've got three guesses to find it. From BASIC, type:

```basic
LOAD "tests/fixtures/moon_mouse.bas"
RUN
```

`LOAD` replaces the program in memory. Answer the pilot's name question, then try crater 5. After the game, `LIST` reveals how it works. The [manual](MANUAL.md) builds it from scratch.

For color and drawing, try `LOAD "tests/fixtures/screen_demo.bas"` followed by `RUN` in an ANSI terminal.

**To leave**, press Ctrl-D on an empty line on macOS or Linux. Save your work first. The executable reads standard input, not a filename argument. From the shell you can also run a saved program like this:

```sh
printf 'LOAD "tests/fixtures/sample.bas"\nRUN\n' | ./build/basic
```

## What's in this BASIC?

This is a dialect, not a C64 emulator. Files are ordinary numbered text, not tokenized PRGs. There are no hardware commands such as `PEEK`, `POKE`, `SYS` or `WAIT`.

| Want to… | Start with… |
| --- | --- |
| Edit or debug a program | [LIST, FIND, DELETE, RENUM, TRON, STOP and CONT](REFERENCE.md#programs-and-files) |
| Keep a score or a list of names | [Variables, strings and arrays](REFERENCE.md#values-names-and-assignment) |
| Calculate or compare | [Arithmetic, comparisons and logic](REFERENCE.md#expressions) |
| Pick a number or take a word apart | [RND, string functions and DEF FN](REFERENCE.md#functions-and-randomness) |
| Make decisions or repeat a task | [IF, FOR, GOTO, GOSUB and ON](REFERENCE.md#decisions-jumps-and-loops) |
| Ask questions or read stored answers | [INPUT, PRINT, DATA and READ](REFERENCE.md#data-and-console-io) |
| Draw on an 80 × 25 screen | [COLOR, PRINT@, PLOT and LINE](REFERENCE.md#screen-and-color) |
| Understand an error | [Limits and diagnostics](REFERENCE.md#limits-and-diagnostics) |

## Working on the interpreter

`make test` builds BASIC and runs golden sessions, allocation-failure checks, seeded parser fuzzing and memory stress. You'll need Bash and Python 3, or use `nix develop --command make test`. `make lint` runs clang-tidy. `make test-mem` uses Valgrind on Linux and skips macOS.

The interpreter lives in `src/basic.c` and its two included files, `src/basic_parser.inc` and `src/basic_runtime.inc`. Terminal input and drawing live in `src/terminal.c` and `src/screen.c`. See [AGENTS.md](AGENTS.md) for the development workflow and [tests/fixtures](tests/fixtures/) for sample files.
