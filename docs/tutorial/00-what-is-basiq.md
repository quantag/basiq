<!-- learn: basiq-language -->
# Program in BASIQ

> BASIQ is a quantum BASIC: the PRINT, IF and GOTO of the first home computers, plus qubits. A program of a few lines runs here in your browser, or on a real IBM quantum computer.

### Three ways in

[**The tutorial →**](01-first-program.md) Eleven chapters, from your first PRINT to teleportation on a real quantum computer. No knowledge of programming or physics needed.

[**The reference →**](../reference.md) Every statement with its syntax and examples.

[**The editor →**](https://learn.qnative.site/basiq/) Examples, Run, Compile to QISA, open and save `.baq` files, Run on IBM Quantum.

BASIQ is open source (Apache-2.0): [github.com/quantag/basiq](https://github.com/quantag/basiq).

## A quantum coin

```basic
10 REM A quantum coin: superposition, then a measurement
20 QUBITS 1
30 H 0
40 MEASURE 0 INTO C
50 IF C = 0 THEN PRINT "Heads" ELSE PRINT "Tails"
60 RUN 100 TIMES
```

`QUBITS 1` gives the program one qubit, in the state |0⟩. The [Hadamard gate](https://learn.qnative.site/gates.html) `H 0` puts it into an equal superposition. `MEASURE 0 INTO C` measures it and stores the result, 0 or 1, in the ordinary variable `C`. From there on it is classic BASIC. `RUN 100 TIMES` runs the whole program 100 times and prints how often each line came out, for example 52 times Tails and 48 times Heads.

## The statements

Quantum: `QUBITS n`, the gates `H X Y Z S T`, the rotations `RX RY RZ` (angles in degrees), `CNOT` (or `CX`), `CZ`, `SWAP`, `MEASURE q INTO v`, `RESET`, `SHOW` (the qubits as Bloch vectors) and `RUN`. Classic: `LET PRINT INPUT IF/THEN/ELSE FOR/NEXT GOTO REM END`. Line numbers can be left out, except on lines that `GOTO` jumps to. The full list is in the [documentation](https://docs.qnative.site/runtimes/basiq.html).

## Teleportation in twelve lines

```basic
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

This is the circuit of the chapter on [teleportation](https://learn.qnative.site/teleportation.html). Lines 70 and 80 apply a gate depending on a measurement made earlier in the same run. On IBM Quantum this becomes a dynamic circuit: the chip measures, and the correction is applied while the qubits are still alive. On a simulator all 1000 runs print "arrived". On real hardware a few runs print "lost", because of noise.

## On IBM Quantum

The first line of the program says where it runs:

```basic
10 CONFIG (QPU=IBM, KEY="your API key", CRN="crn:v1:bluemix:public:quantum-computing:...")
```

The key and the instance (CRN) come from your free IBM Quantum account, see [Run on IBM Quantum](https://learn.qnative.site/ibm.html). The editor sends them only to IBM. The result is labelled with the device and the job id, so it can always be told apart from a simulation. A quantum computer cannot stop in the middle of a run to wait for your program, so on a device a gate may depend on a measurement only as `IF A = 1 THEN`. An angle or a loop cannot depend on one. The editor names the line when a program breaks this rule.

## On your computer

The QNative release has the same language as the program `basiq`: `basiq coin.baq` runs a program, `basiq -c coin.baq` compiles it to C with its quantum part as a table of QISA instructions. See the [BASIQ documentation](https://docs.qnative.site/runtimes/basiq.html).

## Questions

<!-- quiz bq-1 choice 1 -->

**Question.** The coin program runs with `RUN 1000 TIMES` on the simulator. What does it print?

1. 1000 x Heads
2. About 500 x Heads and 500 x Tails
3. Heads and Tails alternately

<details><summary>Answer</summary>

**2.** H gives |0⟩ and |1⟩ with probability ½ each, and every run measures afresh. The counts are close to 500 each but rarely exactly 500.

</details>

<!-- quiz bq-2 choice 2 -->

**Question.** Which line can run on IBM Quantum after `MEASURE 0 INTO A`?

1. `RY 1, A * 90`
2. `FOR I = 1 TO A : X 1 : NEXT`
3. `IF A = 1 THEN X 1`

<details><summary>Answer</summary>

**3.** On a device a measurement can only switch a gate on or off. An angle or a number of repetitions computed from it would need the program to stop mid-run.

</details>

<!-- quiz bq-3 number 1000 0 -->

**Question.** The teleportation program runs on the simulator with `RUN 1000 TIMES`. In how many runs does it print "arrived"?

<details><summary>Answer</summary>

**1000.** With both corrections, Bob's qubit is exactly Alice's state in every run, so undoing it with RY −60° always gives 0. Only noise on real hardware makes runs fail.

</details>
