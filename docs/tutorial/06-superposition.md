<!-- learn: bq-superposition -->
# Superposition and RUN

> The Hadamard gate H puts a qubit into a superposition of 0 and 1: a coin spinning in the air. A measurement makes it land, and RUN counts how it lands over many runs.

## H: a coin in the air

```baq
10 QUBITS 1
20 H 0
30 SHOW 0
40 MEASURE 0 INTO C
50 PRINT C
```

After `H 0` the arrow of the Bloch sphere points to the equator, halfway between 0 and 1. The text says P(1) = 0.5: a measurement gives 1 with probability one half. Run the program several times: sometimes it prints 0, sometimes 1.

The qubit is not secretly 0 or secretly 1 before the measurement, the way a coin under a cup is. Quantum mechanics says the result is decided only when the qubit is measured. Experiments since the 1970s, honoured with the [Nobel Prize in Physics 2022](https://learn.qnative.site/h-epr-bell.html), have confirmed this.

## RUN: many runs at once

Pressing Run a thousand times would be tedious. The statement `RUN` does it for you:

```baq
10 QUBITS 1
20 H 0
30 MEASURE 0 INTO C
40 IF C = 0 THEN PRINT "Heads" ELSE PRINT "Tails"
50 RUN 1000 TIMES
```

`RUN 1000 TIMES` runs all the lines before it 1000 times, each time from the beginning, with new qubits and every variable 0. It does not show every run. It collects what each run printed and shows how often each result came, the most frequent first, for example:

```text
1000 runs on the simulator:
   511 x  Tails
   489 x  Heads
```

The numbers are close to 500 but rarely exactly 500, just as 1000 real coins rarely give exactly 500 heads. One run is called a **shot**. Quantum computers are always used like this: a program runs many shots, and the answer is in the counts.

The rules of RUN: it stands alone on its line, it comes at most once in a program, and the lines after it run once, after the table. `RUN` without a number makes 1000 shots.

## Interference: H twice

If H were a coin toss, two H in a row would be two coin tosses, and the result would still be random. Try it:

```baq
10 QUBITS 1
20 H 0
30 SHOW 0
40 H 0
50 SHOW 0
60 MEASURE 0 INTO C
70 PRINT C
80 RUN 1000 TIMES
```

All 1000 shots give 0. The second H undoes the first. A superposition is not "0 or 1, we don't know which". It is a state with its own direction, and two H turn the arrow back to the north pole. In the language of waves, the two paths to 1 cancel out and the two paths to 0 add up. This is **interference**, and every quantum algorithm uses it.

## Measuring changes the qubit

```baq
10 QUBITS 1
20 H 0
30 MEASURE 0 INTO A
40 H 0
50 MEASURE 0 INTO B
60 PRINT B
70 RUN 1000 TIMES
```

Now the result of the second measurement is random again. The measurement in line 30 made the coin land, and the interference of the two H is gone. Measuring a qubit is not just reading it: it changes it. Delete line 30 and run again to compare.

## Your turn

Write a program with three qubits, each put into superposition with H and measured, that prints the three results as a number from 0 to 7 (A * 4 + B * 2 + C) and runs 800 times. About how often should each number come?

<details><summary>One solution</summary>

```baq
10 QUBITS 3
20 H 0 : H 1 : H 2
30 MEASURE 0 INTO A : MEASURE 1 INTO B : MEASURE 2 INTO C
40 PRINT A * 4 + B * 2 + C
50 RUN 800 TIMES
```

Each of the 8 numbers comes about 100 times. This is a quantum die with eight faces. The [Quantum die](https://learn.qnative.site/game-die.html) game turns it into a six-sided one.

</details>

## Questions

<!-- quiz bq6-1 number 0.5 0.001 -->

**Question.** After `H 0` on a new qubit, what is the probability of measuring 1? Write it as a decimal.

<details><summary>Answer</summary>

**0.5.** H puts the qubit on the equator of the Bloch sphere: 0 and 1 each with probability 0.5.

</details>

<!-- quiz bq6-2 number 0 0 -->

**Question.** A program applies `H 0` twice to a new qubit and measures it with RUN 1000 TIMES. How many shots give 1?

<details><summary>Answer</summary>

**0.** The second H undoes the first: the qubit is back in 0 and every shot reads 0.

</details>

<!-- quiz bq6-3 choice 1 -->

**Question.** What does `RUN 1000 TIMES` show?

1. The output of every one of the 1000 runs
2. How often each different output came
3. Only the output of the last run

<details><summary>Answer</summary>

**2.** RUN collects what each shot printed and counts the different results.

</details>
