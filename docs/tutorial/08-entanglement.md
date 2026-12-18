<!-- learn: bq-entanglement -->
# Entanglement

> Two qubits can be linked so that each alone is a perfect coin toss, yet together they always agree. Einstein called it spooky. In BASIQ it takes two lines.

## CNOT: a gate on two qubits

`CNOT c, t` (controlled NOT, also written `CX`) flips the **target** qubit t when the **control** qubit c is 1, and leaves it alone when c is 0.

```baq
10 QUBITS 2
20 X 0
30 CNOT 0, 1
40 MEASURE 0 INTO A : MEASURE 1 INTO B
50 PRINT A; B
```

Qubit 0 is 1, so qubit 1 is flipped: the program prints 11. Delete line 20 and it prints 00. So far CNOT is the "if" of ordinary logic.

## Twins

Now put the control into superposition first:

```baq
10 QUBITS 2
20 H 0
30 CNOT 0, 1
40 MEASURE 0 INTO A
50 MEASURE 1 INTO B
60 PRINT "Alice: "; A; "  Bob: "; B
70 RUN 1000 TIMES
```

```text
1000 runs on the simulator:
   512 x  Alice: 0  Bob: 0
   488 x  Alice: 1  Bob: 1
```

Alice's qubit gives 0 or 1 at random, and Bob's qubit always gives the same. The results 01 and 10 never come. The two qubits are **entangled**: they no longer have states of their own, only a state together, called a Bell state.

## No arrow for one twin

```baq
10 QUBITS 2
20 H 0
30 CNOT 0, 1
40 SHOW
50 SHOW 0
60 SHOW 1
```

`SHOW` shows the pair: 00 and 11, half each. `SHOW 0` shows qubit 0 alone, and its arrow has length 0: it points nowhere. One half of an entangled pair has no direction of its own. All the information is in the pair.

## Is it just a hidden agreement?

Two gloves in two boxes also "always agree": open one, find a left glove, and you know the other is right. Is entanglement the same? No. In 1964 John Bell showed that measurements at different angles tell the two apart: entangled qubits agree more often than any hidden agreement allows. The [CHSH game](https://learn.qnative.site/game-chsh.html) lets you try it. With gloves the result is fixed in advance; with qubits it is not.

## Three and more

```baq
10 QUBITS 3
20 H 0
30 CNOT 0, 1
40 CNOT 1, 2
50 MEASURE 0 INTO A : MEASURE 1 INTO B : MEASURE 2 INTO C
60 PRINT A; B; C
70 RUN 1000 TIMES
```

Three qubits that always agree: 000 or 111, never anything else. This is a GHZ state, named after Greenberger, Horne and Zeilinger. With a loop it grows to any size the computer has.

## More gates on two qubits

- `CZ a, b` changes the phase when both qubits are 1. It is symmetric: it does not matter which is the control.
- `SWAP a, b` exchanges the states of two qubits.

```baq
10 QUBITS 2
20 X 0
30 SWAP 0, 1
40 MEASURE 0 INTO A : MEASURE 1 INTO B
50 PRINT A; B
```

## Your turn

Make a pair that always *disagrees*: when Alice reads 0, Bob reads 1, and the other way round. One gate more than the twins is enough.

<details><summary>One solution</summary>

```baq
10 QUBITS 2
20 H 0
30 CNOT 0, 1
40 X 1
50 MEASURE 0 INTO A : MEASURE 1 INTO B
60 PRINT A; B
70 RUN 1000 TIMES
```

</details>

## Questions

<!-- quiz bq8-1 number 0 0 -->

**Question.** The twins program runs 1000 times. In how many shots does Alice read 0 and Bob read 1?

<details><summary>Answer</summary>

**0.** The Bell state has only 00 and 11. The results 01 and 10 never come.

</details>

<!-- quiz bq8-2 choice 1 -->

**Question.** Qubit 0 is 0 and qubit 1 is 1. What are they after `CNOT 0, 1`?

1. 1 and 1
2. 0 and 1
3. 0 and 0

<details><summary>Answer</summary>

**2.** The control, qubit 0, is 0: nothing is flipped.

</details>

<!-- quiz bq8-3 choice 2 -->

**Question.** What does SHOW 0 show for one qubit of an entangled pair?

1. An arrow to the north pole
2. An arrow to the equator
3. An arrow of length 0

<details><summary>Answer</summary>

**3.** One half of a Bell pair has no direction of its own: its Bloch vector is 0.

</details>
