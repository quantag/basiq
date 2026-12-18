<!-- learn: bq-first -->
# Your first program

> A program is a list of instructions that a computer carries out one after the other. Here you write your first one, change it and run it, all in this page.

## What you need

Nothing but this page. Every dark box with a **Run** button below is a small editor: the program is on top, and Run carries it out. What the program prints appears under it. You can change the program as you like. **Reset** brings back the version from the book, and **Open in the editor** opens it in the full BASIQ editor, where you can save it as a file.

You do not need to know anything about programming or about quantum physics. The first four chapters teach classic BASIC, the language in which millions of people wrote their first program on home computers in the 1980s. From chapter 5 on, the same language gets qubits.

## Hello, world

By tradition, the first program in a new language prints a greeting. Press **Run**:

```baq
10 PRINT "Hello, world!"
```

The line has three parts:

- `10` is the **line number**. It gives the line a name, so that other lines can refer to it later. In BASIQ line numbers are optional, but they make programs easy to talk about: "look at line 10".
- `PRINT` is a **statement**, an instruction. PRINT writes something on the screen.
- `"Hello, world!"` is a **text**. The quotes mark where it begins and ends. Everything between them is printed exactly as written.

Change the text between the quotes to your name and press Run again. Then try a second line: add `20 PRINT "This is my first program."` on a new line.

## Lines run in order

A program with several lines runs from top to bottom. Line numbers must grow from top to bottom too; they usually go in steps of 10, so that there is room to add a line in between later, such as 15 between 10 and 20.

```baq
10 PRINT "One"
20 PRINT "Two"
30 PRINT "Three"
```

Swap lines 20 and 30 in the editor and run it: BASIQ stops with "line numbers must grow from top to bottom". Lines without a number are fine anywhere, and many programs in this book leave the numbers out except where a `GOTO` needs them.

## The computer as a calculator

Without quotes, PRINT calculates. `+` and `-` are as usual, `*` means multiply, `/` divide and `^` "to the power of".

```baq
10 PRINT 2 + 3
20 PRINT 7 * 6
30 PRINT 10 / 4
40 PRINT 2 ^ 10
50 PRINT (1 + 2) * 3
```

The program prints 5, 42, 2.5, 1024 and 9. Multiplication comes before addition, as in school, and brackets change the order.

## Text and numbers on one line

A semicolon `;` joins things on one line. A comma `,` moves to the next column, which is handy for tables. A semicolon at the very end keeps the next PRINT on the same line.

```baq
10 PRINT "2 + 3 = "; 2 + 3
20 PRINT "A", "B", "C"
30 PRINT 1, 22, 333
40 PRINT "same ";
50 PRINT "line"
```

```text
2 + 3 = 5
A         B         C
1         22        333
same line
```

## Remarks

A line that starts with `REM` (for "remark") is a note for people. The computer skips it. An apostrophe `'` starts a remark at the end of a line.

```baq
10 REM My calculator
20 PRINT 365 * 24    ' hours in a year
```

## When something is wrong

Computers are strict. A misspelled statement or a missing quote stops the program with an error that names the line:

```baq
10 PRINT "Fine"
20 PRNT "Oops"
```

```text
error: line 20: unknown statement: PRNT
```

Errors are normal, also for experienced programmers. Read the message, fix the line, run again. Fix line 20 above.

## Your turn

Write a program that prints how many seconds there are in a day, with a sentence around the number, like `A day has 86400 seconds.`

<details><summary>One solution</summary>

```baq
10 PRINT "A day has "; 24 * 60 * 60; " seconds."
```

</details>

## Questions

<!-- quiz bq1-1 number 14 0 -->

**Question.** What does `PRINT 2 + 3 * 4` print?

<details><summary>Answer</summary>

**14.** Multiplication comes first: 3 * 4 = 12, then 2 + 12 = 14. With brackets, `(2 + 3) * 4` gives 20.

</details>

<!-- quiz bq1-2 choice 1 -->

**Question.** A program has the lines 10, 30 and 20, written in that order. What happens when it runs?

1. The lines run as 10, 20, 30
2. BASIQ stops: line numbers must grow from top to bottom
3. Only line 10 runs

<details><summary>Answer</summary>

**2.** In BASIQ lines run as written, top to bottom, and line numbers must grow in that direction, so the mistake is reported before anything runs.

</details>

<!-- quiz bq1-3 choice 2 -->

**Question.** What does `PRINT "2 + 2"` print?

1. 4
2. 2 + 2 = 4
3. 2 + 2

<details><summary>Answer</summary>

**3.** Between quotes is a text, printed exactly as written. Without quotes, `PRINT 2 + 2` calculates and prints 4.

</details>
