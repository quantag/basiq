<!-- learn: bq-teleport -->
# Measure, then decide: teleportation

> A program can measure a qubit in the middle, and choose its next gates from the result. With this, Alice can send the state of a qubit to Bob with two ordinary bits and one entangled pair.

## IF on a measurement

A measured value is an ordinary variable, so an IF can decide which gate comes next:

```baq
10 QUBITS 2
20 H 0
30 MEASURE 0 INTO A
40 IF A = 1 THEN X 1
50 MEASURE 1 INTO B
60 PRINT A; B
70 RUN 1000 TIMES
```

Qubit 1 copies the coin of qubit 0: the result is 00 or 11. The difference from the twins of the chapter on [entanglement](08-entanglement.md) is that here qubit 0 is measured first and the gate on qubit 1 is chosen afterwards. On a quantum computer this is called **feed-forward** or a dynamic circuit: the chip measures, an electronic controller reads the bit, and decides within microseconds whether to apply the gate, while the other qubits wait.

## Teleportation

Alice has a qubit in some state, here made with `RY 0, 60`. She wants Bob to have that state. She cannot measure it and send the result: a measurement gives only 0 or 1 and destroys the rest. Quantum teleportation, found in 1993, does it with an entangled pair:

```baq
10 REM Teleportation: Alice's state arrives at Bob's qubit
20 QUBITS 3
30 RY 0, 60                  ' the state Alice sends
40 H 1 : CNOT 1, 2           ' a pair for Alice and Bob
50 CNOT 0, 1 : H 0           ' Alice's Bell measurement
60 MEASURE 0 INTO M1 : MEASURE 1 INTO M2
70 IF M2 = 1 THEN X 2        ' Bob's corrections, fed forward
80 IF M1 = 1 THEN Z 2
90 RY 2, -60                 ' undo the state: Bob's qubit reads 0 if it arrived
100 MEASURE 2 INTO BOB
110 IF BOB = 0 THEN PRINT "arrived" ELSE PRINT "lost"
120 RUN 1000 TIMES
```

Step by step:

1. **Line 30.** Qubit 0 is Alice's state. Nobody needs to know it; 60 degrees is only so that we can check the result.
2. **Line 40.** Qubits 1 and 2 become an entangled pair. Qubit 1 is Alice's half, qubit 2 is Bob's, who may be far away.
3. **Lines 50 and 60.** Alice entangles her state with her half of the pair and measures both her qubits. She gets two bits, M1 and M2, each 0 or 1 at random. Her qubit's state is now gone from her side.
4. **Lines 70 and 80.** Alice sends the two bits to Bob by an ordinary channel, a phone call or a radio. Depending on them, Bob applies X, Z, both or nothing. After that his qubit is exactly in Alice's state.
5. **Lines 90 to 110.** A check: turning Bob's qubit back by -60 degrees must give 0 if the state arrived.

On the simulator every one of the 1000 shots prints "arrived". Delete line 70 or 80 and see how many get lost.

## What teleportation is not

Nothing travels faster than light. Bob's qubit is useless until the two bits arrive, and they travel no faster than any message. Alice's original is destroyed by her measurement, so the state is moved, not copied: the [no-cloning theorem](https://learn.qnative.site/no-cloning.html) forbids copies. And only a state is sent, never matter. Teleportation is used in quantum networks and inside quantum computers to move states between qubits that are not neighbours.

The [Teleport game](https://learn.qnative.site/game-teleport.html) lets you play Bob, choosing the corrections yourself.

## Your turn

Teleport a different state: replace both 60 in lines 30 and 90 with 140 (and -140). Does it still arrive in all shots? Now change only line 30 to 140 and leave line 90 at -60. Roughly what fraction arrives now?

<details><summary>Answer</summary>

With matching angles every shot arrives, for any angle. With 140 and -60 Bob's qubit is turned by 80 degrees from 0, so it reads 0 with probability cos²(40°) ≈ 0.59: about 590 shots print "arrived".

</details>

## Questions

<!-- quiz bq10-1 number 2 0 -->

**Question.** How many ordinary bits does Alice send to Bob in teleportation?

<details><summary>Answer</summary>

**2.** M1 and M2: two bits, whatever the state.

</details>

<!-- quiz bq10-2 choice 2 -->

**Question.** Why can teleportation not send a message faster than light?

1. Because the qubits are too slow
2. Because entanglement breaks over long distances
3. Because Bob needs Alice's two bits, which travel as an ordinary message

<details><summary>Answer</summary>

**3.** Without the corrections, Bob's qubit is random. The bits that tell him the corrections travel no faster than light.

</details>

<!-- quiz bq10-3 choice 0 -->

**Question.** After teleportation, what is left of Alice's original state on her side?

1. Nothing: her measurement destroyed it
2. A copy
3. Half of it

<details><summary>Answer</summary>

**1.** The state is moved, not copied. Quantum mechanics forbids copying an unknown state.

</details>
