# Retro BASIC language reference

See the [README](README.md) for building and running, or the [manual](MANUAL.md) for lessons.
This is a line-oriented BASIC, not a C64 emulator. No hardware commands or binary PRG files.
In syntax below, `[ ]` means optional and `...` means repeat. Don't type the brackets.

## A session

```basic
10 DATA "Ada", "Grace"
20 FOR I=1 TO 2
30 READ N$: PRINT I;": ";N$
40 NEXT I
50 STOP
60 PRINT "Done"
RUN
CONT
```

The program prints `1: Ada` and `2: Grace`. `CONT` prints `Done`.
The interpreter reads standard input, not a filename argument. EOF exits (Ctrl-D on Unix).

- A leading decimal line number stores or replaces a line. A number alone deletes it.
  Lines run in numeric order. Tokens are checked on entry; statement syntax is checked at execution.
- Without a number, commands execute immediately (direct mode). Separate statements with `:`.
- `REM text` is a statement; `'` starts a comment even without `:`. Both ignore the rest of the line at execution.
- Keywords and names ignore case. Separate words: `GOTO 20`, not `GOTO20`. Spaces outside strings are generally optional between distinct tokens.

## Programs and files

**Direct only:** `RUN`, `CONT`, `NEW`, `LOAD`, `MERGE`, `DELETE`, `RENUM`.
Other commands, including `SAVE` and `LIST`, can appear in programs.

| Command | Effect |
|---|---|
| `RUN` | Clear variables, arrays, function definitions, loops, return stack and continuation; rebuild DATA and start at the first line. Keeps source, trace setting and random sequence. |
| `CONT` | Resume after `STOP` without resetting variables, stacks or DATA. |
| `NEW` | Erase the program, variables, arrays and user functions. |
| `LIST [range]` | Show numbered source, all lines by default. |
| `DELETE range` | Remove matching lines. Range required. |
| `FIND text` | List lines containing the string expression, case-insensitive, searching the body rather than the line number. |
| `RENUM [start[,step]]` | Renumber in order. Defaults `10,10`; both expressions must give positive integers after truncation. |
| `SAVE path` | Create or overwrite a plain-text file with the numbered source. |
| `LOAD path` | Read a replacement program; clear the old program and variables only on success. Does not run it. |
| `MERGE path` | Apply numbered edits to the current program. Earlier edits survive a later bad line. |
| `TRON` / `TROFF` | Enable / disable `TRACE n` before each executed program line. |

Ranges are inclusive numeric literals: `100`, `100-200`, `100-`, `-200`.
Put `LIST`, `DELETE`, `FIND` and `RENUM` last on their line. Paths are string expressions:
`LOAD "tests/fixtures/sample.bas" : RUN`. Blank file lines are skipped; other lines need numbers.

`RENUM` updates existing targets after `GOTO`, `GOSUB`, `THEN` and in `ON` lists.
Missing targets stay unchanged. **Bare `ELSE 200` is not rewritten**; prefer `ELSE GOTO 200`.
Check `LIST` after renumbering.

Any accepted edit, even a no-op, cancels `CONT` and clears loop, return and DATA state.
A rejected edit that changed nothing preserves them. Ordinary line edits don't clear variables.

## Values, names and assignment

- Names start with a letter or `_`, then letters, digits, `_` or `$`. A final `$` means string.
  Scalars default to `0` or `""`. Avoid keywords: at statement start they take priority over assignment.
- Numbers are single-precision floats (roughly seven significant digits). Examples: `12`, `.5`, `1.2E-3`.
  Printing and conversion to text use `%g` (normally six significant digits, no leading space).
- Integer contexts such as subscripts, coordinates and branch selectors truncate toward zero.
  The number must be finite and the truncated result must fit a signed C `int`. `INT()` differs: it rounds down.
- Strings are byte sequences in double quotes, without escapes. Use `CHR$(34)` for a quote.
  Most text operations stop at a zero byte, so `LEN(CHR$(0))` is `0`.

`[LET] target = expression` assigns a matching type. A target is a scalar or array element:
`A=7`, `LET NAME$="Jo"`, `M(1,2)=A*3`. No automatic assignment conversion.

`DIM name(upper[,upper])[,name(upper[,upper])...]` creates one- or two-dimensional arrays.
Bounds are inclusive from zero; negative upper bounds become zero. `DIM A(2),B$(1,3)` gives
three numbers and eight strings, initially zero or empty. Dimension before use. Repeating `DIM`
resets that array; failed allocation leaves its previous contents intact. `A` and `A(0)` are separate.

## Expressions

Parentheses group expressions. From tightest to loosest, one precedence level per row:

| Operators | Meaning |
|---|---|
| Unary `+` `-` | Identity and numeric negation. `-2^2` is `4`. |
| `^` | Power, right associative: `2^3^2` is `512`. |
| `*` `/` | Multiply, divide. |
| `+` `-` | Add or concatenate; subtract. |
| `=` `<>` `<` `<=` `>` `>=` | Equal, unequal, less, at most, greater, at least. |
| `NOT` | Logical negation. |
| `AND` | Logical conjunction. |
| `OR` | Logical disjunction. |

Other binary operators associate left, including chained comparisons. Comparisons and logical
operations return `1` or `0`. Logic requires numbers, treats nonzero as true and evaluates both sides.
If either operand is a string, `+` joins text and comparisons use case-sensitive byte order after
converting both to text. Thus `"N="+3` gives `"N=3"`, and `"10"<2` is true.

## Functions and randomness

Calls require parentheses, even with no arguments. In expressions, `name(...)` tries a user
function first, then a built-in, then an array. A bare name reads a scalar.

| Call | Result |
|---|---|
| `ABS(x)` / `SGN(x)` | Magnitude / sign (`-1`, `0`, `1`). |
| `INT(x)` | Floor: `INT(-1.2)` gives `-2`. |
| `SQR(x)` | Square root. |
| `LOG(x)` / `EXP(x)` | Natural logarithm / e raised to x. |
| `SIN(x)` / `COS(x)` / `TAN(x)` | Trigonometric functions, radians. |
| `ATN(x)` | Arctangent in radians. |
| `RND()` / `RND(x)` | Next number from 0 inclusive to 1 exclusive for omitted or positive x. Zero repeats the last (generates one if needed); negative reseeds with its magnitude and draws. |
| `LEN(s)` | Byte count. |
| `ASC(s)` | First unsigned byte, or 0 for empty text. |
| `CHR$(n)` | One byte from the low eight bits of n. |
| `LEFT$(s,n)` / `RIGHT$(s,n)` | First / last n bytes. |
| `MID$(s,start[,n])` | From position 1 or later, for n bytes or to the end. `MID$("BASIC",2,3)` gives `"ASI"`. |
| `INKEY$()` | Poll for one byte; `""` if none available. |
| `GETKEY$()` | Wait for one byte. Without raw key input, read a line and buffer remaining bytes for either key function. Empty line or EOF returns `""` in this fallback. |

String arguments `s` accept numbers as formatted text. Slice lengths clamp to available bytes
(minimum zero); starts below 1 become 1. The one-argument math routines from `ABS` through
`ATN` above use zero for string inputs, not numeric text parsing. Domain errors and overflow
can yield NaN or infinity rather than a BASIC error.

`RANDOMIZE [seed]` seeds from the clock or an integer expression (zero becomes one).
The first unseeded draw also uses the clock. Try `RANDOMIZE 42 : PRINT RND(),RND(0)`.

`DEF FNname(parameter)=expression` defines or replaces a one-argument function when executed.
The name must begin with `FN` as one word. The body extends to `:` or line end and is evaluated
at call time. The parameter temporarily replaces the same-named scalar; other variables are live.
The argument and result keep their actual types. Example: `DEF FNDBL(X)=X*2 : PRINT FNDBL(6)`.

## Decisions, jumps and loops

- `IF condition THEN branch [ELSE branch]` selects a line number alone or a colon-separated
  statement list on each side. Nonzero numbers and nonempty strings are true. The conditional
  covers the rest of the line. A false test scans to the first `ELSE`; avoid nested inline tests.
  Example: `IF A<0 THEN PRINT "NEG" ELSE PRINT "OK"`.
- `GOTO line` selects the next program line. `GOSUB line` first saves the next line for `RETURN`.
  Returns are last-in, first-out. Targets are numeric literals, not expressions or labels.
- `ON x GOTO line[,line...]` and `ON x GOSUB line[,line...]` select by position starting at 1.
  Out-of-list selectors fall through. Example: `ON CHOICE GOSUB 100,200,300`.
- Jumps and `RETURN` change the **next line**. Later `:` statements can still run before transfer;
  put transfers last. A direct jump checks the target but doesn't start program execution.
- `FOR v=start TO limit [STEP increment]` initializes a numeric scalar and saves the limit and
  step (default 1, never zero). `NEXT [v]` increments the innermost loop variable and repeats
  while at or below the limit for positive steps, at or above for negative steps. A supplied name
  must match. The test is at `NEXT`, so the body runs at least once even if already past the limit.
  Direct loops must fit one input line: `FOR I=3 TO 1 STEP -1 : PRINT I : NEXT I`.
- `END` finishes immediately. `STOP` pauses immediately; `CONT` resumes at the saved next line,
  not after the colon. Normal completion, `END` and program errors leave no continuation.

## Data and console I/O

- `DATA item[,item...]` supplies quoted strings or expressions. Direct DATA appends immediately.
  `RUN` collects the first DATA on each line in source order before execution, even on skipped lines.
  Expressions are evaluated again when execution reaches DATA, but those results are discarded.
  Prefer constants and one DATA per line.
- `READ target[,target...]` consumes successive values with assignment type rules. A failed
  assignment still consumes its item. `RESTORE` rewinds to the first item, with no line argument.
- `INPUT ["prompt";] target[,target...]` prints `? ` by default. A literal prompt replaces it;
  a comma can replace the semicolon. Example: `INPUT "Name, age? ";N$,A`.
  One line is split at commas even inside quotes. Fields are trimmed; string fields lose paired
  outer quotes. Numeric fields use the leading number or zero. Missing fields are empty, extras ignored.
- `PRINT [items]` writes to standard output. Separate expressions with `;` for no gap or `,`
  for one space. A final `;` suppresses the newline; a final comma alone does not. Bare `PRINT`
  gives a blank line. `SPC(n)` prints n spaces (minimum zero); `TAB(n)` advances to column n
  (minimum one space). Each PRINT counts from column 1. These helpers are PRINT items only.
  Example: `PRINT "Name";TAB(12);"Score"`.

## Screen and color

Coordinates are **row, column**, starting at `(1,1)` in the upper left of a 25 × 80 screen.

| Statement | Effect |
|---|---|
| `CLS` | Clear and home the cursor. |
| `LOCATE r,c` | Move the terminal and screen cursors. The screen buffer clamps coordinates to its edges. |
| `COLOR fg[,bg]` | Set text colors. ANSI 0–7: black, red, green, yellow, blue, magenta, cyan, white; 8–15 are bright. Other values and omitted background select terminal defaults. |
| `PRINT@ r,c[,items]` | Write to the screen buffer at the clamped position, with PRINT separators but no TAB/SPC. Wrap at column 80; row 25 doesn't scroll. |
| `PLOT r,c[,mark]` | Draw one cell. Off-screen points are ignored. |
| `LINE r1,c1,r2,c2[,mark]` | Draw including both endpoints. Both must be in bounds. |

A mark is the first byte of a string or the low byte of a number. Missing, empty or zero means `*`.
Try `CLS : COLOR 14,4 : PRINT@ 2,3,"Hi" : LINE 3,3,3,12,"-"`.
Ordinary PRINT bypasses the screen buffer. Redraws require an ANSI terminal; for redirected or
non-ANSI output set `BASIC_SCREEN_FALLBACK=1` to see changed rows as `SCREEN row text`.

## Limits and diagnostics

- Numbered source: 255 bytes per line including number and spacing, excluding LF. Direct input:
  1,022 bytes before LF. INPUT reads up to 511 bytes including any LF. Identifiers retain the
  first 127 bytes and quoted literals the first 255. Computed strings grow dynamically.
- Source numbers: 0 through `INT_MAX` (usually 2,147,483,647). `RENUM` stops at 2,147,483,647.
  References pass through float, so integers above 16,777,216 may round.
- 64 active user calls; 512 shared recursive parser entries, **not** 512 parentheses. Program,
  variable, function, array, DATA and loop/return storage grow as memory permits.

Program diagnostics add `IN n`. Set `BASIC_ERROR_CONTEXT=1` for `AT COLUMN n` when a token
position is available. Errors don't undo earlier statements. The next input can be a correction.

| Message | Check |
|---|---|
| `SYNTAX ERROR` | Unknown statement, bad token, unclosed quote, missing punctuation or unexpected trailing text. |
| `LINE TOO LONG` | Shorten the input or split the program line. |
| `ILLEGAL DIRECT` | A direct-only command appeared in a program. |
| `TYPE MISMATCH` | Wrong value type for the target, function, operator or command. |
| `ILLEGAL QUANTITY` | Integer conversion out of range or nonfinite, excessive source number, or invalid LINE endpoint. |
| `BAD ARGUMENTS` | Wrong function argument count, zero STEP, invalid RENUM start/step or renumbering overflow. |
| `DIVISION BY ZERO` | Zero divisor in `/`. |
| `BAD SUBSCRIPT` | Wrong array rank or index, or undimensioned INPUT/READ array. |
| `UNDEF'D STATEMENT` | Missing jump target or unknown array in an expression or assignment. Check function spelling too. |
| `NEXT WITHOUT FOR` | No matching innermost loop in this mode. |
| `RETURN WITHOUT GOSUB` | Empty return stack. |
| `CAN'T CONTINUE` | No saved stopping point. |
| `OUT OF DATA` | READ passed the last item. |
| `INPUT ERROR` | INPUT could not read a line. |
| `FUNCTION NESTING TOO DEEP` / `EXPRESSION TOO COMPLEX` | User call / parser depth limit reached. |
| `OUT OF MEMORY` | Allocation failed or array size overflowed. |
| `FILE NOT FOUND` / `FILE ERROR` | Cannot open for LOAD/MERGE, or cannot open, write or close for SAVE. |
| `LOAD ERROR IN "path" LINE n: reason` | Physical file line in LOAD or MERGE: `MISSING LINE NUMBER`, `LINE TOO LONG`, `ILLEGAL QUANTITY` or `SYNTAX ERROR`. |
