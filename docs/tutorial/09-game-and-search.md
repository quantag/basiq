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

Four cards lie face down, numbered 00, 01, 10 and 11. One is the ace. An ordinary search turns cards over one by one, and needs up to three looks. Lov Grover found in 1996 that a quantum computer needs fewer: for four cards, a single look.

```baq
10 REM Grover's search on two qubits: find the card 11 in one look
20 QUBITS 2
30 H 0 : H 1                 ' all four cards at once
40 CZ 0, 1                   ' the oracle marks card 11
50 H 0 : H 1 : X 0 : X 1     ' the diffusion
60 CZ 0, 1
70 X 0 : X 1 : H 0 : H 1
80 MEASURE 0 INTO A : MEASURE 1 INTO B
90 PRINT "Card: "; B; A
100 RUN 100 TIMES
```

All 100 shots find card 11. How it works:

1. Line 30 puts the two qubits into an equal superposition of all four cards.
2. The **oracle** in line 40 recognises the ace and marks it by flipping its phase. It does not say which card it is: the probabilities are still a quarter each.
3. The **diffusion** in lines 50 to 70 turns that phase into probability, the trick of the chapter on [angles and phases](07-angles.md). The marked card's amplitude grows and the others cancel.

For N cards, Grover's search needs about √N looks instead of N. For a million cards that is about 800 instead of up to a million. The ace sits in the oracle; to hide another card, put X gates around the CZ. For card 01 (B = 0, A = 1): `40 X 1 : CZ 0, 1 : X 1`.

## Your turn

Change the oracle so that the search finds card 10, then run it.

<details><summary>One solution</summary>

Card 10 means B = 1 and A = 0, so qubit 0 is the one that must be 1 for CZ: flip it before and after.

```baq
10 QUBITS 2
20 H 0 : H 1
30 X 0 : CZ 0, 1 : X 0       ' the oracle marks card 10
40 H 0 : H 1 : X 0 : X 1
50 CZ 0, 1
60 X 0 : X 1 : H 0 : H 1
70 MEASURE 0 INTO A : MEASURE 1 INTO B
80 PRINT "Card: "; B; A
90 RUN 100 TIMES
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
