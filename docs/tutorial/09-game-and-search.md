<!-- learn: bq-algorithms -->
# A game and a search

> With superposition, interference and entanglement you can already write programs that do something no ordinary coin or computer can: a game the quantum player always wins, and a search that finds a card in one look.

## The quantum penny game

In 1999 the physicist David Meyer described a game. A coin starts heads up in a closed box. The quantum player may act on it, then you may flip it or leave it (you cannot see it), then the quantum player acts again. If the coin ends heads up, the quantum player wins. With an ordinary coin you would win half the time. Play it:

```baq
10 PRINT "The coin starts HEADS. I move, you move, I move."
20 PRINT "If it ends HEADS, I win."
30 QUBITS 1
40 H 0                                   ' my move
50 INPUT "Flip the coin? (1 = yes, 0 = no)"; F
60 IF F = 1 THEN X 0                     ' your move
70 H 0                                   ' my move again
80 MEASURE 0 INTO C
90 IF C = 0 THEN PRINT "HEADS. I win again!" ELSE PRINT "TAILS. You win!"
100 INPUT "Again? (1 = yes)"; G
110 IF G = 1 THEN GOTO 30
```

You lose every time. Heads is 0, tails is 1. The first H puts the coin on the equator of the Bloch sphere, pointing along the x axis. Flipping it with X does not move an arrow that points along the x axis, because X is a half-turn about exactly that axis. The second H brings it back to heads, flip or no flip.

## Grover's search

Four cards lie face down, numbered 0 to 3. One is the ace. An ordinary search turns cards over one by one, and needs up to three looks. Lov Grover found in 1996 that a quantum computer needs fewer: for four cards, a single look. In BASIQ it is one statement, `SEARCH`, QISA's search command:

```baq
10 REM Grover's search: find the ace, card 3, among four
20 QUBITS 2
30 SEARCH 0 TO 1 WHERE X = 3 INTO CARD
40 PRINT "Card: "; CARD
50 RUN 100 TIMES
```

All 100 shots find card 3. The two qubits hold a number X from 0 to 3, and `WHERE X = 3` says which number you are looking for. `SEARCH` does the rest: it puts the qubits in superposition, runs as many rounds of Grover's search as give the best chance, and `INTO CARD` measures the qubits and checks the number on the condition. A number that passes is the answer. When a shot measures a number that does not, which Grover's search allows (for four cards it never happens, for eight it happens about once in 18 shots), the variable gets -1: "not found in this shot", never a wrong card.

The condition can be any calculation, and the qubits can be more. Here the search looks among 64 numbers for those that leave 3 when divided by 7 and are larger than 20:

```baq
10 QUBITS 6
20 SEARCH 0 TO 5 WHERE X MOD 7 = 3 AND X > 20 INTO N
30 PRINT N
40 RUN 100 TIMES
```

Almost every shot gives one of the six answers 24, 31, 38, 45, 52 and 59; a shot that missed prints -1. For N numbers, Grover's search needs about √N looks instead of N. For a million that is about 800 instead of up to a million.

## Inside SEARCH: the oracle and the diffusion

`SEARCH` is short, but it is not magic. It is made of two steps that repeat, and BASIQ can write them out too. `PHASE 0 TO 2 WHERE X = 5` is the **oracle**: it flips the phase of the states where the condition is true. It does not say which number that is: the probabilities stay equal. The **diffusion**, H gates around a phase flip of 0, turns that phase into probability, the trick of the chapter on [angles and phases](07-angles.md). `BLOCK` gives a name to lines that repeat, and `CALL` runs them. Here is what `SEARCH 0 TO 2 WHERE X = 5` does, step by step:

```baq
10 QUBITS 3
20 H 0 TO 2
30 BLOCK GROVER
40   PHASE 0 TO 2 WHERE X = 5                         ' the oracle marks 5
50   H 0 TO 2 : PHASE 0 TO 2 WHERE X = 0 : H 0 TO 2   ' the diffusion
60 END BLOCK
70 CALL GROVER 2 TIMES
80 MEASURE 0 TO 2 INTO N
90 PRINT "Found: "; N
100 RUN 1000 TIMES
```

About 945 shots in 1000 find 5, and the others print another number: here `MEASURE` gives what the qubits showed, a **measurement**, and nothing checks it. That is the difference from `SEARCH ... INTO N`, which checks the number and gives -1 when a shot missed. One round of oracle and diffusion turns the state a little towards the marked number. With N numbers the best is about π/4 · √N rounds: one for 4, two for 8, three for 16. More rounds turn past the answer, and the chance falls again. Try `CALL GROVER 3 TIMES`. `SEARCH` counts the marked numbers and chooses the rounds itself.

On IBM Quantum both `SEARCH` and `PHASE` become ordinary gates, CX and RZ, so the same program runs on a real chip.

## Shor's algorithm: PERIOD

Grover finds a number. Peter Shor showed in 1994 that a quantum computer can also find the **period** of a function, and that this breaks a number into its factors. Take 15 and the powers of 7: 7^X MOD 15 gives 1, 7, 4, 13, 1, 7, 4, 13, ... and repeats every 4 steps. The period 4 tells you the factors: 7² MOD 15 = 4, and the common divisors of 4 - 1 and 4 + 1 with 15 are 3 and 5. In BASIQ the quantum part is one statement, `PERIOD`, QISA's period command:

```baq
10 QUBITS 8
20 PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R
30 IF R > 0 THEN H = 7 ^ (R / 2) MOD 15
40 IF R < 0 THEN PRINT "missed" ELSE PRINT "period "; R; ": 15 = "; GCD(H - 1, 15); " x "; GCD(H + 1, 15)
50 RUN 1000 TIMES
```

About 9 shots in 10 find the period 4 and 15 = 3 x 5. In the others the measured number gives no period that passes the check on 7^X MOD 15 (a measured 0 says nothing at all), so R is -1 and the shot prints "missed". Inside, `PERIOD` puts the qubits in superposition, writes 7^X MOD 15 into the phase of each state, and runs the quantum Fourier transform, which turns a period into peaks that the measurement finds. For 15 an ordinary computer is faster, of course. Shor's algorithm matters for numbers with hundreds of digits, which need far more qubits than any chip has today.

## Your turn

Change the search so that it finds all numbers from 0 to 15 whose square leaves 4 when divided by 15, then run it.

<details><summary>One solution</summary>

Four qubits hold the numbers 0 to 15. Four of them qualify, and the search finds each about equally often; a shot that missed prints -1.

```baq
10 QUBITS 4
20 SEARCH 0 TO 3 WHERE X * X MOD 15 = 4 INTO N
30 PRINT N
40 RUN 100 TIMES
```

</details>

## Questions

<!-- quiz bq9-1 number 0 0 -->

**Question.** In the penny game you answer 1 (flip) every time, for 50 games. How many do you win?

<details><summary>Answer</summary>

**0.** X leaves the state after H unchanged, so the second H always gives heads: you win none.

</details>

<!-- quiz bq9-2 choice 1 -->

**Question.** What does the oracle of Grover's search do?

1. It measures the marked card
2. It flips the phase of the marked card
3. It sets the marked card's probability to 1

<details><summary>Answer</summary>

**2.** The oracle only changes a phase, which a measurement cannot see. The diffusion turns it into probability.

</details>

<!-- quiz bq9-3 number 3 0 -->

**Question.** Four cards, one ace, turned over one at a time without a quantum computer. How many looks does it take in the worst case to know where the ace is?

<details><summary>Answer</summary>

**3.** After three cards that were not the ace, the fourth must be it: three looks. Grover's search needs one.

</details>

<!-- quiz bq9-4 number 2 0 -->

**Question.** Grover's search among 8 numbers with one marked. How many rounds of oracle and diffusion give the best chance?

<details><summary>Answer</summary>

**2.** About π/4 · √8 ≈ 2.2 rounds, so two. Three rounds turn past the answer.

</details>
