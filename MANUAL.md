# The Little BASIC Book

*A computer, a missing mouse, and you*

Somewhere on the moon a very small astronaut has lost her way. There are nine craters she might be hiding in. Your ship has enough fuel for three sweeps of the radar.

By the time we find her, you'll have written a computer game. All you need to know about programming to get started is where the Enter key is.

**Contents** · [First words](#1-first-words) · [A program to keep](#2-a-program-to-keep) · [Meet the pilot](#3-meet-the-pilot) · [Decisions](#4-which-crater) · [Loops](#5-three-sweeps-of-the-radar) · [Chance](#6-hide-the-mouse) · [Subroutines](#7-a-title-of-our-own) · [Save and play](#8-save-and-play) · [Workshop](#the-workshop) · [Repairs](#the-repair-shop) · [Command card](#pocket-command-card)

## Before you begin

Open a terminal in the project folder. Type these two lines **in the shell**, pressing Enter after each one. See [the setup instructions](README.md#switch-it-on) for requirements and the Nix alternative.

```sh
make build/basic
./build/basic
```

The computer now waits quietly. No `READY` sign, no question mark. Go ahead and type! From here on, the **Type** boxes are for BASIC. Press Enter after each line. **You'll see** boxes show results; don't type those. If you're asked a question, type your answer and press Enter.

To leave BASIC, press Ctrl-D on an empty line. Anything you haven't saved will disappear. If you already have a program in memory, save it before starting the lessons.

## 1. First words

**Type**

```basic
PRINT "HELLO, PROGRAMMER!"
PRINT 2+3*4
```

**You'll see**

```text
HELLO, PROGRAMMER!
14
```

`PRINT` means “put this on the screen.” Inside quotation marks BASIC copies what you wrote. Outside them, it does the arithmetic. Try `PRINT "2+3*4"` to catch it in the act.

The star `*` means multiply. BASIC does `3*4` before adding 2. Want the addition done first? `PRINT (2+3)*4` makes 20. Use `-` to subtract, `/` to divide and `^` for powers: `PRINT 2^3` gives 8.

**Try it:** A moon biscuit costs 3 cents. You buy four with a 20-cent piece. Ask BASIC how much change you get.

## 2. A program to keep

So far BASIC has done each job immediately. Let's give it a job to remember.

**Type**

```basic
NEW
10 PRINT "*** MOON MOUSE ***"
30 PRINT "STAND BY"
LIST
```

**You'll see**

```text
10 PRINT "*** MOON MOUSE ***"
30 PRINT "STAND BY"
```

`NEW` cleared the old program. A number at the start told BASIC to **store** the line instead of obeying it. `LIST` shows your instructions. Type `RUN` to see what they do.

Now slip a line between the other two:

```basic
20 PRINT "CALLING ALL PILOTS"
RUN
```

```text
*** MOON MOUSE ***
CALLING ALL PILOTS
STAND BY
```

BASIC follows the numbers, not the order you typed them in. That's why we leave gaps. To replace line 20, type a new line 20. To erase it, type just `20` and press Enter.

**Try it:** Change the message on line 20. Check it with `LIST` and run it again. Leave the program in memory. From now through Chapter 8 we'll change just a few lines at a time.

## 3. Meet the pilot

Imagine a row of little boxes, each with a name on the lid. A **variable** is one of those boxes.

**Type**

```basic
FUEL=3
FUEL=FUEL-1
PRINT FUEL
```

You'll see `2`. The second line says “take the old contents of FUEL, subtract one, and put the answer back.” That's **assignment**. You can write `LET FUEL=3` if you like. `fuel` and `FUEL` open the same box.

Numbers go in boxes like `FUEL`. Text goes in boxes with a dollar sign, like `NAME$`. Programmers call a piece of text a *string*.

Replace two lines and add a third:

```basic
20 INPUT "PILOT'S NAME? ";NAME$
30 HOLE=3
40 PRINT "WELCOME, ";NAME$;"!"
RUN
```

When BASIC asks, type `Ada` without quotes. Here's the conversation on a terminal that shows your typing:

```text
*** MOON MOUSE ***
PILOT'S NAME? Ada
WELCOME, Ada!
```

`INPUT` waits for you. The semicolons in `PRINT` put the pieces side by side. The space after the comma is **inside** the quotes. For a space supplied by BASIC, try `PRINT "WELCOME",NAME$`. To make one new string, try `PRINT "CAPTAIN "+NAME$`.

`RUN` empties the variable boxes and starts the program afresh. That's why line 30 puts the mouse back in crater 3 every time.

**Try it:** Run again and give yourself a splendidly long space name. Then type `PRINT NAME$` after the program finishes. Does BASIC still know you?

## 4. Which crater?

Let's give the pilot one guess. Keep lines 10, 20, 30 and 40. **Add these lines:**

```basic
60 INPUT "CRATER (1-9)? ";GUESS
70 IF GUESS=HOLE THEN 130
80 IF GUESS<HOLE THEN PRINT "HIGHER" ELSE PRINT "LOWER"
100 PRINT "OUT OF FUEL! LOOK IN CRATER ";HOLE
110 END
130 PRINT "SQUEAK! NICE FLYING, ";NAME$;"!"
140 END
RUN
```

Try 5. You'll see `LOWER` and the out-of-fuel message. `RUN` again and try 3.

Read line 70 aloud: “If the guess equals the hiding place, then go to line 130.” Here `=` **asks a question** instead of putting a value in a box. A true answer sends us straight to the squeak. A false answer lets us go on to 80.

`<` means “less than.” Line 80 chooses one message or the other. `END` at 110 keeps a pilot who missed from wandering into the winner's celebration!

A jump without a question is `GOTO 130`. Don't change line 70 to that unless you want everybody to win.

**Try it:** Type `PRINT 3=3,3>5,3<>5`. You'll get `1 0 1`. True is 1; false is 0. `<>` means “not equal.” Try `PRINT GUESS>=1 AND GUESS<=9`. Both tests must pass. `OR` needs only one; `NOT` turns the answer around.

## 5. Three sweeps of the radar

One guess isn't much of a game. Before we alter it, try this on **one unnumbered line**:

```basic
FOR I=1 TO 3 : PRINT I : NEXT I
```

```text
1
2
3
```

A colon separates jobs on the same line. `FOR` puts 1 into `I`. `PRINT` shows it. `NEXT` adds 1 and goes back to the job just after `FOR`. When `I` reaches 4, the loop is over.

Now replace the welcome on line 40 and add two more lines:

```basic
40 FOR TURN=1 TO 3
50 PRINT "RADAR SWEEP ";TURN
90 NEXT TURN
RUN
```

What did we put inside the loop? Type `LIST 40-90` after playing. Each trip asks for a guess, checks it and gives a hint. A correct guess jumps out to 130. Only three misses in a row take us to line 100.

**Try it:** Count down instead of up:

```basic
FOR I=5 TO 1 STEP -1 : PRINT I; : NEXT I : PRINT "GO!"
```

The final semicolon after `I` keeps the next output on the same line: `54321GO!`. Try `STEP -2` and predict what will happen before you press Enter.

## 6. Hide the mouse

By now even the ship's cat knows where to look. Let's move the mouse.

```basic
RANDOMIZE 42
PRINT RND(1)
PRINT RND(0)
```

```text
0.252345
0.252345
```

`RND(1)` picks a fraction from zero up to, but not including, one. `RND(0)` lets you peek at that same pick again. `RANDOMIZE 42` starts a repeatable sequence. That's handy for testing a game.

Here's how to make a crater number. Multiply the fraction by 9. Drop the fractional part with `INT` to get 0 through 8. Add 1 for 1 through 9.

**Replace line 30**, then give the game a test flight:

```basic
30 HOLE=INT(RND(1)*9)+1
RANDOMIZE 42
RUN
```

Enter `Ada`, then try `5`, `2` and `3` when asked. You'll get `LOWER`, `HIGHER` and finally a squeak. Play again with just `RUN`. The generator goes on to its next pick rather than starting over.

**Try it:** How would you roll a six-sided die? Check your idea by typing `FOR I=1 TO 10 : PRINT INT(RND(1)*6)+1 : NEXT I`.

## 7. A title of our own

Let's put the title and instructions in their own little program, called a **subroutine**.

```basic
10 GOSUB 200
200 PRINT "*** MOON MOUSE ***"
210 PRINT "ONE LOST MOUSE. NINE CRATERS. THREE RADAR SWEEPS."
220 RETURN
RUN
```

`GOSUB` is like putting a bookmark in a book before turning to the map at the back. `RETURN` brings you back to the next line, number 20. `GOTO` doesn't leave a bookmark. Keep `GOSUB` at the end of its line in this BASIC.

**Try it:** Add `205 PRINT "A GAME BY ADA"` with your own name. Don't forget the two `END` lines above the subroutine. What would happen if the computer reached `RETURN` without a bookmark?

## 8. Save and play

You've written a complete game. Type `LIST` to admire it. Compare it with the [whole listing](tests/fixtures/moon_mouse.bas) if you missed a step.

Choose a filename nobody is using. **SAVE writes over an existing file.**

```basic
SAVE "my-mouse.bas"
```

The file is ordinary text in the folder where you started BASIC. If you see an error, don't clear your program! Pick a writable folder and save again. Once you've saved successfully, try putting the game away and bringing it back:

```basic
NEW
LOAD "my-mouse.bas"
RUN
```

`LOAD` replaces the program in memory. `RUN` starts it. You can also load our copy with `LOAD "tests/fixtures/moon_mouse.bas"` from the project folder.

Here's a complete flight with `RANDOMIZE 42` just before `RUN`. The pilot typed the name and the numbers after the question marks.

```text
*** MOON MOUSE ***
ONE LOST MOUSE. NINE CRATERS. THREE RADAR SWEEPS.
PILOT'S NAME? Ada
RADAR SWEEP 1
CRATER (1-9)? 5
LOWER
RADAR SWEEP 2
CRATER (1-9)? 2
HIGHER
RADAR SWEEP 3
CRATER (1-9)? 3
SQUEAK! NICE FLYING, Ada!
```

**Your mission:** Add a score. A rescue on sweep 1 earns 30 points, sweep 2 earns 20, sweep 3 earns 10. Where could you insert a line so only a winner gets points? Hint: try `135 PRINT "SCORE: ";(4-TURN)*10`.

## The workshop

These are independent experiments. Save your game before starting. Each `NEW` clears the previous program.

### Draw a radar display

```basic
NEW
10 CLS
20 COLOR 2,4
30 PRINT@ 2,3,"HI"
40 PLOT 2,4,"X"
50 LINE 3,1,3,6,"-"
RUN
```

Look near the top left in a color terminal. The `X` has landed right on the `I`!

```text
  HX
------
```

`CLS` clears the screen. `COLOR` picks ink and background. `PRINT@` places text, `PLOT` marks one spot, and `LINE` joins two spots. Count **row first, then column**, from 1 at the top left. There are 25 rows and 80 columns. `LOCATE 5,1` moves the cursor to the start of row 5.

**Try it:** Change line 50 to `50 LINE 3,1,9,7,"*"`. Now make a second diagonal to form a big X. If nothing appears, see [screen output modes](REFERENCE.md#screen-and-color).

**For your game:** After loading your saved game, try `205 LINE 3,1,3,18,"="` and `208 LOCATE 4,1` with `5 CLS` to start the title at the top. Save the experiment under a new name.

### The quickest key in space

Type `PRINT GETKEY$()` and press Enter. Now press `Q`. On a terminal with single-key input you'll see `Q` without pressing Enter again. If BASIC is waiting for a whole line, press Enter too.

`INKEY$()` checks without waiting. It returns the empty string `""` if no key is ready. Which would you use to start a game? Which would you use to steer a ship that keeps moving?

### A supply of spare parts

```basic
NEW
10 DATA 3,4,5
20 READ A,B,C
30 PRINT A+B+C
40 RESTORE
50 READ A
60 PRINT A
RUN
```

You'll see `12`, then `3`. Imagine a finger moving along the `DATA` list. Each `READ` takes the next item. `RESTORE` moves the finger back to the start. Try removing line 40. Can you explain `OUT OF DATA IN 50`?

### Pigeonholes for numbers

```basic
NEW
10 DIM N(3)
20 N(1)=10
30 N(2)=20
40 N(3)=N(1)+N(2)
50 PRINT N(3)
RUN
```

`DIM` makes a row of boxes called an **array**. `N(3)` now holds 30. Here's a spare box: `N(0)`. Counting from zero gives us **four** boxes, not three.

Try `DIM M(2,3) : M(1,2)=42 : PRINT M(1,2)` for a grid. Or use `DIM PILOT$(3)` for names. Could you store the three guesses from the game in an array and print them at the end?

### Make a new instruction for your calculator

```basic
NEW
10 DEF FNSQ(X)=X*X
20 PRINT FNSQ(6)
RUN
```

This **function** is a recipe. Give it 6 and it returns 36. Unlike a subroutine, a function gives you a value you can use inside a calculation. Try `PRINT FNSQ(3)+FNSQ(4)`.

### Cut up a word

```basic
PRINT LEFT$("COMMODORE",4)
PRINT MID$("COMMODORE",5,3)
PRINT RIGHT$("COMMODORE",4)
PRINT CHR$(65)
PRINT ASC("Z")
```

```text
COMM
ODO
DORE
A
90
```

`MID$` starts at letter 5 and takes 3 letters. Count the first letter as 1. `CHR$` turns a character code into text; `ASC` goes the other way. Can you make BASIC print `MOON` using just the beginning of `MOONLIGHT`?

### Lay out a scoreboard

```basic
PRINT "A";TAB(5);"B"
PRINT "X";SPC(3);"Y"
```

```text
A   B
X   Y
```

`TAB(5)` aims for column 5. `SPC(3)` always adds three spaces. Replace `A` and `X` with `ADA` to see the difference.

## The repair shop

### Fix a mistake without starting again

```basic
NEW
10 NAME="ADA"
20 PRINT NAME$
RUN
```

```text
TYPE MISMATCH IN 10
```

BASIC is trying to fit text into a number box. The `10` tells us **where**. Type just the replacement line and run again:

```basic
10 NAME$="ADA"
RUN
```

There's `ADA`. Line 20 never went away. When something goes wrong, try `LIST` before reaching for `NEW`.

### Watch the computer work

```basic
NEW
10 REM GREET LOOP
20 FOR I=1 TO 2
30 PRINT "HI"
40 NEXT I
TRON
RUN
TROFF
```

```text
TRACE 10
TRACE 20
TRACE 30
HI
TRACE 40
TRACE 30
HI
TRACE 40
```

`REM` leaves a note for humans. An apostrophe also starts a comment. `TRON` switches tracing on, `TROFF` switches it off. Notice which line the loop goes back to. Why isn't it 20?

### Stop the clock

```basic
NEW
10 PRINT "BEFORE"
20 STOP
30 PRINT "AFTER"
RUN
```

You'll see `BEFORE`. Type `CONT` to see `AFTER`. While stopped you can check variables with `PRINT`. If you edit the program, use `RUN` instead. `END` finishes a program; it doesn't save a place.

### Make room for new lines

```basic
NEW
10 PRINT "HELLO"
20 GOTO 40
30 PRINT "SKIPPED"
40 END
RENUM 100,10
LIST
```

```text
100 PRINT "HELLO"
110 GOTO 130
120 PRINT "SKIPPED"
130 END
```

`RENUM` started at 100 and counted by tens. It even repaired the jump. Type `FIND "PRINT"` to see both messages, then `RUN` to discover which one gets printed. `DELETE 120-130` would remove **both** those numbered lines, including the destination of the jump. How would you fix it?

## Pocket command card

| I want to… | Type this |
| --- | --- |
| See a program or part of it | `LIST` or `LIST 20-90` |
| Replace line 20 / erase just that line | `20 PRINT "HELLO"` / `20` |
| Start over with an empty memory | `NEW` (save first!) |
| Start a program / resume after STOP | `RUN` / `CONT` |
| Save / bring it back | `SAVE "game.bas"` / `LOAD "game.bas"` |
| Add lines from another file | `MERGE "extras.bas"` (matching numbers are replaced) |
| Ask a question | `INPUT "NAME? ";N$` |
| Find a mistake | `LIST`, `TRON`, `RUN`, then `TROFF` |
| Leave BASIC | Ctrl-D on an empty line |

Ready for more? Keep the [language reference](REFERENCE.md) beside you. It has [error messages](REFERENCE.md#limits-and-diagnostics), the [function catalogue](REFERENCE.md#functions-and-randomness) and all the commands we didn't need on the moon.
