<!-- learn: bq-ibm -->
# On a real quantum computer

> Every program of this book so far ran on a simulator, an exact calculation in your browser. One line at the top sends the same program to a quantum computer of IBM Quantum.

## What you need

1. A free IBM Cloud account with an instance of IBM Quantum Platform, plan "Open". It gives a limited amount of quantum computer time per month, enough for the small programs of this book.
2. Your **API key** and the **CRN** of your instance, both on the dashboard of [quantum.cloud.ibm.com](https://quantum.cloud.ibm.com/). The page [Run on IBM Quantum](https://learn.qnative.site/ibm.html) explains where to find them.

## The CONFIG line

```basic
10 CONFIG QPU=IBM, KEY="your API key", CRN="crn:v1:bluemix:public:quantum-computing:us-east:a/...::"
```

`CONFIG` says where `RUN` runs. `QPU=IBM` means IBM Quantum, `QPU=SIM` (the default) the simulator. KEY and CRN are your account, and `DEVICE="ibm_marrakesh"` picks a device other than the default. The whole program, settings included, stays one `.baq` file.

Put your own values in the program below and press Run. A job may wait in IBM's queue for a few minutes; the editor shows its progress.

```baq
10 CONFIG QPU=IBM, KEY="your API key", CRN="your CRN"
20 QUBITS 2
30 H 0
40 CNOT 0, 1
50 MEASURE 0 INTO A
60 MEASURE 1 INTO B
70 PRINT A; B
80 RUN 1000 TIMES
```

The key goes only to IBM: from your browser to iam.cloud.ibm.com for a token and to quantum.cloud.ibm.com for the job. Do not share a program file that still has your key in it. If your browser cannot reach IBM, the program `basiq` of the QNative release runs the same file on your computer.

## Reading the result

A result from IBM names the device and the job, so it can always be told apart from a simulation and looked up in your IBM account:

```text
1000 runs on IBM Quantum (ibm_fez, job d1a2b3c4e5f6):
   489 x  00
   478 x  11
    19 x  01
    14 x  10
```

(The numbers here are an illustration.) Results the simulator says never happen, like 01 and 10 for the twins, are the device's **noise**: real qubits are disturbed by their surroundings, and gates and measurements make small errors. A few percent is normal for small programs; longer programs collect more noise. This is the main problem quantum computing works on today.

## What a device can do

The program runs on the chip as one dynamic circuit: the gates, the measurements in the middle, and the gates chosen by `IF` on a measurement. Everything the program prints is computed afterwards, for each shot, from the bits the device measured. Because the chip cannot stop and wait for the rest of BASIC in the middle of a shot, three rules hold for the lines before RUN, and the editor names the line when one is broken:

1. **A gate depends on measurements only through IF**: `IF A = 1 THEN X 2`, `IF A <> 0 THEN Z 1`, or `IF A = 1 AND B = 0 THEN ...` on variables measured one after the other.
2. **An IF on a measurement chooses gates or prints, not both, and does not jump with GOTO.** PRINT and calculations with measured values are free.
3. **Qubit numbers, angles, FOR and GOTO do not depend on measurements**, and MEASURE does not stand inside an IF on a measurement.

Everything in this book's chapters follows these rules, teleportation included. A program that breaks one still runs on the simulator.

```baq
10 CONFIG QPU=IBM, KEY="k", CRN="c"
20 QUBITS 2
30 MEASURE 0 INTO A
40 RY 1, A * 90
50 MEASURE 1 INTO B
60 RUN 10 TIMES
```

This one is refused before anything is sent: "line 40: on a device, an angle cannot come from a measurement".

## What happens on the way

IBM's chips only run their own few gates, on qubits that are wired to each other. Before a job is sent, QNative compiles the program for the device: it picks well-calibrated qubits that are connected, and rewrites H, CNOT and the rotations into the device's native gates. The [chapter on compiling](https://learn.qnative.site/compiling.html) shows this for an example. The "Compile to QISA" button of the [editor](https://learn.qnative.site/basiq/) shows the program as QNative's instructions before that step.

## Questions

<!-- quiz bq11-1 choice 1 -->

**Question.** A twins program on IBM Quantum gives 19 times 01. What is the most likely reason?

1. The qubits were not entangled
2. Noise of the device
3. A mistake in BASIQ

<details><summary>Answer</summary>

**2.** The simulator never gives 01 for the twins. A few percent of such results on real hardware come from noise.

</details>

<!-- quiz bq11-2 choice 2 -->

**Question.** Which line can run on IBM Quantum after `MEASURE 0 INTO A`?

1. `RY 1, A * 90`
2. `FOR I = 1 TO A : X 1 : NEXT`
3. `IF A = 1 THEN X 1`

<details><summary>Answer</summary>

**3.** On a device a measurement can only switch a gate on or off.

</details>

<!-- quiz bq11-3 choice 0 -->

**Question.** How can you tell a result from IBM Quantum from a simulation?

1. It names the device and the job
2. It always has more shots
3. It is always 50:50

<details><summary>Answer</summary>

**1.** Every table names where it ran: "on the simulator", or IBM Quantum with the device and the job number.

</details>
