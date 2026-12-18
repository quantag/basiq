<!-- learn: bq-angles -->
# Angles and phases

> H puts a qubit halfway between 0 and 1. Rotations put it anywhere on the Bloch sphere: closer to 0, closer to 1, or around the equator, where the difference only shows through interference.

## RY: turning the arrow

`RY 0, 60` turns the arrow of qubit 0 by 60 degrees from the north pole towards the south pole. The further it turns, the more likely a measurement gives 1:

```baq
10 QUBITS 1
20 RY 0, 60
30 SHOW 0
40 MEASURE 0 INTO C
50 PRINT C
60 RUN 1000 TIMES
```

About a quarter of the shots give 1. The rule: after turning by an angle θ, the probability of 1 is sin²(θ/2). For 60 degrees that is sin²(30°) = 0.25. Some values to remember:

| Angle | 0 | 60 | 90 | 120 | 180 |
|---|---|---|---|---|---|
| P(1) | 0 | 0.25 | 0.5 | 0.75 | 1 |

RY 0, 180 is the same as X: the arrow is upside down. Angles in BASIQ are always in degrees, and may be negative: `RY 0, -60` turns back.

## A loop over angles

A loop can try many angles. `SIN` computes the expected value, so the program checks quantum mechanics against the formula:

```baq
10 QUBITS 1
20 FOR T = 0 TO 180 STEP 30
40 ONES = 0
50 FOR I = 1 TO 200
60 RESET 0 : RY 0, T
70 MEASURE 0 INTO C
80 ONES = ONES + C
90 NEXT I
100 PRINT T; " degrees: "; ONES / 200; ", expected "; SIN(T / 2) ^ 2
110 NEXT T
```

`RESET 0` puts qubit 0 back into 0, so each pass of the inner loop prepares a fresh qubit. The measured fraction comes close to the formula, never exactly, because 200 shots are a sample.

## RX: another axis

`RX` turns the arrow about a different axis, the x axis. The probabilities are the same as with RY, but the arrow ends up on a different side of the sphere:

```baq
10 QUBITS 2
20 RY 0, 90
30 RX 1, 90
40 SHOW 0
50 SHOW 1
```

Both qubits have P(1) = 0.5, yet their arrows point in different directions. That difference is called the **phase**.

## Phase gates: Z, S, T and RZ

`RZ q, angle` turns the arrow around the vertical axis, like a spinning top. It does not move the arrow up or down, so it never changes the probabilities of 0 and 1. `Z` is RZ by 180 degrees, `S` by 90 and `T` by 45.

```baq
10 QUBITS 1
20 H 0
30 SHOW 0
40 S 0
50 SHOW 0
60 S 0
70 SHOW 0
```

The arrow walks around the equator in steps of 90 degrees. A measurement would give 0 or 1 with probability one half each time.

## Making the phase visible

If a phase never changes what a measurement shows, why care? Because H turns phase into probability. H, then a phase gate, then H again:

```baq
10 QUBITS 1
20 H 0
30 Z 0
40 H 0
50 MEASURE 0 INTO C
60 PRINT C
70 RUN 1000 TIMES
```

Without line 30 every shot gives 0, as you saw in the last chapter. With `Z` every shot gives 1. Replace Z with S: now it is half and half. The phase changes how the two paths interfere. Quantum algorithms work by steering phases so that wrong answers cancel and right answers add up.

## Your turn

Find an angle for RY so that a qubit gives 1 in about 90% of the shots. Then check your guess with RUN 1000 TIMES.

<details><summary>One solution</summary>

sin²(θ/2) = 0.9 gives θ/2 ≈ 71.6 degrees, so θ ≈ 143 degrees.

```baq
10 QUBITS 1
20 RY 0, 143
30 MEASURE 0 INTO C
40 PRINT C
50 RUN 1000 TIMES
```

</details>

## Questions

<!-- quiz bq7-1 number 0.75 0.001 -->

**Question.** What is the probability of measuring 1 after `RY 0, 120` on a new qubit?

<details><summary>Answer</summary>

**0.75.** sin²(60°) = (√3/2)² = 0.75.

</details>

<!-- quiz bq7-2 choice 2 -->

**Question.** Which gate never changes the probabilities of 0 and 1 when the qubit is measured right after it?

1. X
2. H
3. T

<details><summary>Answer</summary>

**3.** T is a phase gate: it turns the arrow around the vertical axis and leaves its height, and so the probabilities, unchanged.

</details>

<!-- quiz bq7-3 number 1000 0 -->

**Question.** The program "Making the phase visible", with Z in line 30, runs 1000 times. How many shots give 1?

<details><summary>Answer</summary>

**1000.** H Z H is the same as X: every shot gives 1.

</details>
