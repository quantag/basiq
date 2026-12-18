<!-- learn: bq-qubit -->
# The qubit

> A bit is 0 or 1. A qubit, the bit of a quantum computer, can be more than that, but whenever you look at it, it shows a 0 or a 1. This chapter gives a program its first qubits.

## Bits

Everything in an ordinary computer is made of bits. A bit is a switch with two positions, written 0 and 1. Eight bits store a letter, millions store a photo. A bit can be read as often as you like, and reading it does not change it.

## Qubits

A quantum computer stores information in qubits: tiny physical systems that obey quantum mechanics. In IBM's quantum computers a qubit is a superconducting circuit on a chip cooled to a hundredth of a degree above absolute zero. A qubit has two basic states, also called 0 and 1. What makes it special is what happens between them, which is the subject of the next chapters. Here we start with what a qubit has in common with a bit.

## QUBITS and MEASURE

```baq
10 QUBITS 1
20 MEASURE 0 INTO A
30 PRINT "The qubit reads "; A
```

`QUBITS 1` gives the program one qubit. Qubits are numbered from 0, so this one is qubit 0. A new qubit is in the state 0.

`MEASURE 0 INTO A` looks at qubit 0 and puts what it shows, 0 or 1, into the ordinary variable `A`. From there on, A is a number like any other: you can print it, compare it, compute with it.

## X: the NOT gate

Operations on qubits are called **gates**. The simplest is `X`: it turns 0 into 1 and 1 into 0, like the NOT of ordinary logic.

```baq
10 QUBITS 1
20 X 0
30 MEASURE 0 INTO A
40 PRINT "After X the qubit reads "; A
```

Try `X 0` twice, three times. Every X flips it once more.

## Several qubits

`QUBITS 3` gives qubits 0, 1 and 2. Each gate names the qubit it works on:

```baq
10 QUBITS 3
20 X 0
30 X 2
40 MEASURE 0 INTO A : MEASURE 1 INTO B : MEASURE 2 INTO C
50 PRINT A; B; C
```

The program prints 101. A loop can apply gates too, because a qubit number may be any expression:

```baq
10 QUBITS 4
20 FOR Q = 0 TO 3
30 X Q
40 NEXT
50 FOR Q = 0 TO 3
60 MEASURE Q INTO M
70 PRINT M;
80 NEXT
```

## Looking inside: SHOW

A program can peek at its qubits without measuring them. That is impossible on a real quantum computer, which is exactly why a simulator is good for learning. `SHOW 0` draws qubit 0 as an arrow in a sphere, the [Bloch sphere](https://learn.qnative.site/bloch-sphere.html). Up, at the north pole, is 0. Down, at the south pole, is 1.

```baq
10 QUBITS 1
20 SHOW 0
30 X 0
40 SHOW 0
```

Under the spheres, the text says the same in numbers: P(1) is the probability that a measurement gives 1, and x, y, z are where the arrow points. `SHOW` without a number shows the probabilities of every combination of all qubits, as bars.

## So far, nothing quantum

Everything in this chapter could be done with ordinary bits. A qubit that is only ever 0 or 1 is just a bit. The next chapter puts the arrow somewhere between the poles, and that is where quantum computing begins.

## Questions

<!-- quiz bq5-1 number 1 0 -->

**Question.** A program applies `X 0` three times to a new qubit, then measures it. What does it read?

<details><summary>Answer</summary>

**1.** 0, then 1, 0, 1: an odd number of flips gives 1.

</details>

<!-- quiz bq5-2 choice 2 -->

**Question.** A program has `QUBITS 2`. Which line is an error?

1. `X 0`
2. `X 1`
3. `X 2`

<details><summary>Answer</summary>

**3.** Two qubits are numbered 0 and 1. BASIQ stops with "qubits are numbered 0 to 1".

</details>

<!-- quiz bq5-3 choice 1 -->

**Question.** Where does the arrow of SHOW point for a qubit in the state 1?

1. Up, to the north pole
2. Down, to the south pole
3. Sideways, to the equator

<details><summary>Answer</summary>

**2.** 0 is the north pole and 1 the south pole of the Bloch sphere.

</details>
