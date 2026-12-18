<!-- learn: bq-loops -->
# Loops and chance

> Computers are good at doing the same thing many times. FOR repeats a block of lines, GOTO jumps, and RND brings chance into a program.

## FOR ... NEXT

```baq
10 FOR I = 1 TO 5
20 PRINT I; " squared is "; I * I
30 NEXT I
```

`FOR I = 1 TO 5` sets I to 1 and runs the lines down to `NEXT`. At NEXT, I grows by 1 and the lines run again, until I has been 5. The variable after NEXT may be left out.

`STEP` changes how much I grows, also backwards:

```baq
10 FOR K = 10 TO 0 STEP -2
20 PRINT K;
30 PRINT " ";
40 NEXT
50 PRINT
60 PRINT "Lift-off!"
```

A `PRINT` with nothing after it ends the line.

## Adding up

A loop and a variable together add things up. This program adds the numbers from 1 to 100, the sum that the young Carl Friedrich Gauss is said to have found in his head:

```baq
10 SUM = 0
20 FOR I = 1 TO 100
30 SUM = SUM + I
40 NEXT
50 PRINT "1 + 2 + ... + 100 = "; SUM
```

## GOTO and END

`GOTO 20` jumps to line 20 and goes on from there. This is why line numbers exist. With an IF, GOTO makes a loop that runs until something happens:

```baq
10 N = 1
20 PRINT N
30 N = N * 2
40 IF N < 100 THEN GOTO 20
50 PRINT "over 100"
60 END
70 PRINT "never printed"
```

`END` stops the program. `IF N < 100 THEN 20` is a short form of `IF N < 100 THEN GOTO 20`.

A GOTO back without a way out runs forever: `10 GOTO 10`. In the editor, **Stop** ends such a program.

## Chance: RND

`RND(6)` is a whole number from 1 to 6, like a die. `RND` alone is a number between 0 and 1.

```baq
10 FOR I = 1 TO 10
20 PRINT RND(6);
30 PRINT " ";
40 NEXT
```

Run it several times: the numbers change. They are not truly random. The computer computes them with a formula from a starting value, so the same start would give the same numbers again. In chapter 6 you will meet randomness of a different kind.

## A game: guess the number

```baq
10 SECRET = RND(100)
20 TRIES = 0
30 INPUT "Guess my number (1 to 100)"; G
40 TRIES = TRIES + 1
50 IF G = SECRET THEN PRINT "Right, in "; TRIES; " tries!" : END
60 IF G < SECRET THEN PRINT "Higher." ELSE PRINT "Lower."
70 GOTO 30
```

Everything from the first four chapters is in it: variables, INPUT, IF, GOTO and RND. With a clever strategy, halving what is left each time, you never need more than 7 tries.

## Your turn

Write a program that throws two dice 10 times and prints each pair and its sum. Then make it count how many times the sum was 7.

<details><summary>One solution</summary>

```baq
10 SEVENS = 0
20 FOR I = 1 TO 10
30 A = RND(6) : B = RND(6)
40 PRINT A; " + "; B; " = "; A + B
50 IF A + B = 7 THEN SEVENS = SEVENS + 1
60 NEXT
70 PRINT "Sevens: "; SEVENS
```

</details>

## Questions

<!-- quiz bq4-1 number 4 0 -->

**Question.** How many numbers does `FOR K = 1 TO 10 STEP 3` go through?

<details><summary>Answer</summary>

**4.** K is 1, 4, 7 and 10: four numbers. The next, 13, is past 10.

</details>

<!-- quiz bq4-2 number 5050 0 -->

**Question.** What does the program "Adding up" print as the sum?

<details><summary>Answer</summary>

**5050.** 1 + 100, 2 + 99, ... make 50 pairs of 101: 50 * 101 = 5050.

</details>

<!-- quiz bq4-3 choice 0 -->

**Question.** Why is RND not truly random?

1. It is computed by a formula from a starting value
2. It only gives whole numbers
3. It is the same in every program

<details><summary>Answer</summary>

**1.** A computer's random numbers come from a formula: from the same start, the same sequence. They look random, which is enough for games.

</details>
