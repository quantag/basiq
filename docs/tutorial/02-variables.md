<!-- learn: bq-variables -->
# Variables and questions

> A variable is a box with a name that holds a number. With variables a program remembers things, and with INPUT it asks you for them.

## A box with a name

```baq
10 LET APPLES = 5
20 LET PRICE = 2
30 PRINT "You pay "; APPLES * PRICE; " euros"
```

`LET APPLES = 5` puts the number 5 into a box called `APPLES`. Wherever the program later writes `APPLES`, the computer uses the number inside. The word `LET` may be left out: `APPLES = 5` does the same.

Names are made of letters and digits and start with a letter: `A`, `SCORE`, `M1`. Upper and lower case are the same, so `score` and `SCORE` are one box. A variable that was never given a value holds 0.

## Changing a variable

The `=` of LET is not the `=` of mathematics. It means "compute the right side, then put the result into the box on the left". So this line makes sense, although in mathematics it would not:

```baq
10 SCORE = 10
20 SCORE = SCORE + 1
30 PRINT SCORE
```

Line 20 takes the 10 out of the box, adds 1 and puts 11 back. Counting like this is one of the most common things in programs.

## Asking with INPUT

`INPUT` stops the program, shows a question and waits for you to type a number. The number goes into a variable.

```baq
10 INPUT "How old are you"; AGE
20 PRINT "In ten years you will be "; AGE + 10
```

Run it: a field appears under the output. Type a number and press Enter. The text in quotes is the question; BASIQ adds a question mark. In BASIQ, variables hold numbers only, so INPUT asks for a number.

## A small calculator

```baq
10 INPUT "First number"; A
20 INPUT "Second number"; B
30 PRINT A; " + "; B; " = "; A + B
40 PRINT A; " * "; B; " = "; A * B
50 PRINT A; " / "; B; " = "; A / B
```

Try it with 7 and 2. What happens if the second number is 0?

## More arithmetic

Some useful functions:

- `INT(x)`: the whole part, `INT(3.7)` is 3.
- `ABS(x)`: without a sign, `ABS(-2)` is 2.
- `SQR(x)`: the square root, `SQR(16)` is 4.
- `a MOD b`: the remainder of a division, `17 MOD 5` is 2.
- `SIN(x)` and `COS(x)` of an angle in degrees, and `PI`. You will meet them again with qubits.

```baq
10 INPUT "Minutes"; M
20 PRINT M; " minutes are "; INT(M / 60); " hours and "; M MOD 60; " minutes"
```

## Your turn

Write a program that asks for the side of a square and prints its area and its perimeter.

<details><summary>One solution</summary>

```baq
10 INPUT "Side of the square"; S
20 PRINT "Area: "; S * S
30 PRINT "Perimeter: "; 4 * S
```

</details>

## Questions

<!-- quiz bq2-1 number 8 0 -->

**Question.** What does this program print? `10 N = 3`, `20 N = N + 5`, `30 PRINT N`

<details><summary>Answer</summary>

**8.** Line 20 takes 3 out of N, adds 5 and puts 8 back.

</details>

<!-- quiz bq2-2 number 0 0 -->

**Question.** A program's only line is `10 PRINT TOTAL`. What does it print?

<details><summary>Answer</summary>

**0.** A variable that was never given a value holds 0.

</details>

<!-- quiz bq2-3 number 3 0 -->

**Question.** What is `23 MOD 4`?

<details><summary>Answer</summary>

**3.** 23 = 5 * 4 + 3: the remainder is 3.

</details>
