<!-- learn: bq-reference -->
# BASIQ reference

> Every statement, operator and function of BASIQ, with its syntax, what it does and an example you can run. For a first introduction, start with the tutorial at [Your first program](tutorial/01-first-program.md).

Contents: [A program](#a-program) · [Numbers, texts and variables](#numbers-texts-and-variables) · [Expressions](#expressions) · [Functions](#functions) · [Classic statements](#classic-statements) · [Quantum statements](#quantum-statements) · [RUN](#run) · [CONFIG](#config) · [Rules of a device](#rules-of-a-device) · [Compiling to QISA](#compiling-to-qisa) · [Errors](#errors) · [Limits](#limits)

In the syntax lines, words in capitals are written as shown, *italic* words stand for something you choose, and parts in [brackets] may be left out.

## A program

A BASIQ program is a text, kept as one file with the extension `.baq`. Each line holds one or more statements.

- **Line numbers** are optional. A line may start with a whole number, which names it for `GOTO` and in error messages. Numbered lines must grow from top to bottom, and a number may be used once. Lines run in the order they are written.
- **Several statements on one line** are separated by a colon `:`.
- **Remarks:** `REM` as a statement, or an apostrophe `'`, starts a remark that runs to the end of the line.
- **Case:** keywords and variable names may be written in any case. `print`, `Print` and `PRINT` are the same.
- A program ends after its last line, at `END`, or after `RUN` and the lines that follow it.

```baq
10 REM Lines, colons and remarks
PRINT "no number needed"
20 PRINT "one" : PRINT "two"      ' two statements on one line
30 print "any case"
```

## Numbers, texts and variables

**Numbers** are written as `42`, `-3.5`, `.25` or `1.5E3` (1500). BASIQ computes with double-precision floating point and prints up to 6 significant digits: `2/3` prints as 0.666667, and very large or small numbers in the E form, like 1.234E-06.

**Texts** are written in double quotes, `"Hello"`, and appear only in `PRINT` and in the question of `INPUT`. A text cannot contain a double quote and must end on the same line.

**Variables** hold numbers. A name starts with a letter, is made of letters and digits, and has at most 15 characters: `A`, `M1`, `SCORE`. A variable that was never set is 0. Names of gates are allowed as variables too: `X = 1` sets a variable, `X 0` is the gate. Keywords such as `PRINT` or `RND` cannot be names.

## Expressions

An expression computes a number. From the strongest binding to the weakest:

| Operators | Meaning | Example | Value |
|---|---|---|---|
| `( )` | brackets | `(1 + 2) * 3` | 9 |
| `^` | power, right to left | `2 ^ 3 ^ 2` | 512 |
| `-` (in front) | negative | `-2 ^ 2` | -4 |
| `* / MOD` | multiply, divide, remainder (left to right) | `17 MOD 5` | 2 |
| `+ -` | add, subtract | `5 - -2` | 7 |
| `= <> < > <= >=` | compare: 1 if true, 0 if false | `3 > 2` | 1 |
| `NOT` | 1 for 0, 0 for anything else | `NOT 1 = 2` | 1 |
| `AND` | 1 if both are not 0 | `1 < 2 AND 3 < 4` | 1 |
| `OR` | 1 if either is not 0 | `0 OR 7` | 1 |

`a MOD b` has the sign of b: `-3 MOD 2` is 1, `3 MOD -2` is -1. Division by 0 stops the program with an error.

```baq
10 PRINT 1 + 2 * 3; " "; (1 + 2) * 3; " "; 2 ^ 10; " "; 17 MOD 5
20 PRINT 3 > 2; " "; 3 = 2; " "; NOT 0; " "; 1 = 1 AND 2 = 3
```

## Functions

| Function | Value | Example |
|---|---|---|
| `RND` | a random number from 0 to 1 (less than 1) | `RND` → 0.342275 |
| `RND(n)` | for n of 2 or more, a whole number from 1 to n | `RND(6)` → 4 |
| `INT(x)` | the largest whole number not above x | `INT(3.7)` → 3, `INT(-3.7)` → -4 |
| `ABS(x)` | x without its sign | `ABS(-2)` → 2 |
| `SQR(x)` | the square root; x must not be negative | `SQR(16)` → 4 |
| `SIN(a)`, `COS(a)` | sine and cosine of an angle in degrees | `SIN(30)` → 0.5 |
| `GCD(a, b)` | the greatest common divisor of two whole numbers | `GCD(48, 18)` → 6 |
| `PI` | 3.14159... | `PI` |

`a ^ b MOD m` with whole numbers is worked out exactly, however large a ^ b would be: `7 ^ 100 MOD 15` → 1. That is the modular power Shor's algorithm needs.

RND uses the simulator's random numbers, which a program run with `basiq --seed n` repeats exactly.

## Classic statements

### LET

`[LET] variable = expression`

Computes the expression and stores the result in the variable. The word LET may be left out.

```baq
10 LET A = 5
20 B = A * 2
30 B = B + 1
40 PRINT A; " "; B
```

### PRINT

`PRINT [item [; | , item] ... [; | ,]]`

Prints texts and values of expressions. Between items, `;` joins them directly and `,` moves to the next column (columns are 10 characters wide). A `;` or `,` at the end keeps the next PRINT on the same line. PRINT alone ends the line.

```baq
10 PRINT "Sum: "; 2 + 3
20 PRINT "A", "B", "C"
30 PRINT "same ";
40 PRINT "line"
50 PRINT
60 PRINT "after an empty line"
```

### INPUT

`INPUT ["question";] variable`

Shows the question with a question mark, waits for a number and stores it in the variable. In the browser a field appears under the output. Inside a program with `RUN`, INPUT asks in the first shot only and every other shot uses the same answer. A program with INPUT cannot be compiled (`basiq -c`), because the compiled circuit needs every value in advance.

```baq
10 INPUT "How many qubits"; N
20 PRINT "A register of "; N; " qubits has "; 2 ^ N; " basis states"
```

### IF ... THEN ... ELSE

`IF condition THEN statements [ELSE statements]`<br>`IF condition THEN line`

When the condition is not 0, runs the statements after THEN; otherwise those after ELSE, if any. Statements are separated by `:` and all belong to the IF. Everything is written on one line. `THEN 100` is short for `THEN GOTO 100`.

```baq
10 N = 7
20 IF N MOD 2 = 0 THEN PRINT "even" ELSE PRINT "odd" : PRINT "(really odd)"
30 IF N > 5 AND N < 10 THEN PRINT "between 5 and 10"
40 IF N = 7 THEN 60
50 PRINT "skipped"
60 PRINT "done"
```

### FOR ... NEXT

`FOR variable = start TO end [STEP step]` ... `NEXT [variable]`

Runs the lines between FOR and NEXT for each value of the variable from start to end, growing by step (1 if left out; may be negative). If start is already past end, the lines do not run at all. Loops may be nested 16 deep.

```baq
10 FOR I = 1 TO 3
20 FOR J = 10 TO 30 STEP 10
30 PRINT I * J;
40 PRINT " ";
50 NEXT J
60 PRINT
70 NEXT I
```

### GOTO

`GOTO line`

Continues the program at the line with that number. A GOTO to a missing line stops the program with an error when it is reached.

```baq
10 N = 1
20 PRINT N;
30 N = N * 3
40 IF N < 1000 THEN GOTO 20
```

### END

`END`

Stops the program. Lines after it run only if a GOTO jumps there.

### REM and '

`REM any text` · `statement ' any text`

A remark for people; the program ignores it.

## Quantum statements

Qubits are numbered from 0. Wherever a qubit number or an angle is expected, any expression may stand, such as `Q + 1` or `T / 2`. Angles are in degrees.

The one-qubit statements (`H`, `X`, `Y`, `Z`, `S`, `T`, `RX`, `RY`, `RZ`, `MEASURE`, `RESET`, `PHASE`, `SEARCH`, `PERIOD`, `BV`, `MIN`, `COUNT`, `AMPEST`, `COLLISION`, `SIMON`) also take a range of qubits, `first TO last`: `H 0 TO 2` is `H 0 : H 1 : H 2`.

### QUBITS

`QUBITS n`

Makes a new register of n qubits, numbered 0 to n-1, all in the state 0. It must come before the first gate. The simulator takes 1 to 12 qubits, a device up to 64. QUBITS again starts a new register.

### H

`H q`

The Hadamard gate: 0 becomes an equal superposition of 0 and 1, and so does 1 (with the opposite phase). H twice is nothing at all.

```baq
10 QUBITS 1
20 H 0
30 SHOW 0
```

### X, Y, Z

`X q` · `Y q` · `Z q`

Half-turns of the Bloch sphere about the x, y and z axes. X flips 0 and 1 (the NOT gate). Z flips the phase of 1 and leaves the probabilities alone. Y flips 0 and 1 and also changes the phase.

```baq
10 QUBITS 3
20 X 0 : Y 1 : H 2 : Z 2
30 SHOW 0 : SHOW 1 : SHOW 2
```

### S, T

`S q` · `T q`

Phase gates: a quarter turn (90 degrees) and an eighth of a turn (45 degrees) about the z axis. S twice is Z; T twice is S.

### RX, RY, RZ

`RX q, angle` · `RY q, angle` · `RZ q, angle`

Turn qubit q about the x, y or z axis by the angle in degrees. From 0, RX and RY by an angle θ give 1 with probability sin²(θ/2). RZ changes only the phase.

```baq
10 QUBITS 1
20 RY 0, 60
30 MEASURE 0 INTO C
40 PRINT C
50 RUN 1000 TIMES
```

### CNOT, CX

`CNOT control, target` · `CX control, target`

Controlled NOT: flips the target where the control is 1. With the control in superposition it entangles the two qubits. The two qubits must be different.

```baq
10 QUBITS 2
20 H 0
30 CNOT 0, 1
40 SHOW
```

### CZ

`CZ a, b`

Controlled Z: flips the phase where both qubits are 1. It is symmetric in a and b. `H b : CZ a, b : H b` is the same as `CNOT a, b`.

### SWAP

`SWAP a, b`

Exchanges the states of two different qubits.

### MEASURE

`MEASURE q INTO variable` · `MEASURE first TO last INTO variable`

Measures qubit q: the variable becomes 0 or 1, with the probabilities of the qubit's state, and the qubit is left in the state that was measured. Measuring it again without a gate in between gives the same value.

With a range, every qubit is measured and the variable gets the number they spell: qubit `first` is the lowest bit. After `X 0 : X 2`, `MEASURE 0 TO 2 INTO N` gives N = 5 (binary 101).

```baq
10 QUBITS 1
20 H 0
30 MEASURE 0 INTO A
40 MEASURE 0 INTO B
50 IF A = B THEN PRINT "same" ELSE PRINT "different"
60 RUN 1000 TIMES
```

### RESET

`RESET q` · `RESET first TO last`

Puts qubit q back into 0, whatever its state was. If q was entangled, the other qubits are left as if q had been measured.

### SHOW

`SHOW q` · `SHOW`

`SHOW q` shows qubit q on the Bloch sphere: in the browser as a drawing, everywhere as a line of text with P(1), the probability of measuring 1, and the arrow's coordinates x, y, z. An arrow shorter than 1 means the qubit is entangled with others. `SHOW` alone shows the probability of every basis state of the register as bars; in a label such as `01` the rightmost digit is qubit 0. SHOW does not disturb the qubits. Real quantum computers cannot do this; on a device SHOW is left out. Inside a program with RUN, SHOW draws in the first shot only.

```baq
10 QUBITS 2
20 X 0
30 SHOW
40 SHOW 0
```

### What a variable gets: measurements, answers and estimates

QISA separates five kinds of result ([the specification](https://github.com/quantag/qnative/blob/main/docs/qarm_isa.md), section 3.1), and BASIQ keeps them apart:

| statement | what the variable gets | kind |
|---|---|---|
| `MEASURE ... INTO A` | what the qubits showed in this shot | a **measurement**: nothing is checked |
| `SEARCH`, `PERIOD`, `BV`, `COLLISION`, `SIMON` `... INTO A` | a number that passed the instruction's check on the condition or function | a **verified** answer |
| the same, when this shot or these tries found none | -1 | **not found**: not a proof that there is none |
| `MIN ... INTO V` | an X found by Dürr-Høyer | verified as an X; the least with high probability |
| `COUNT`, `AMPEST ... INTO C, E` | the estimate, and in E its error bound | an **estimate**: within E with probability at least 8/π² |
| an error before the run: "no X makes the condition true" | nothing runs | **classical**: BASIQ checked every X on the CPU |

A shot is one run of the circuit, so the probability of success is per shot: RUN's table shows how many shots found the answer and how many printed -1. On a device the checks run on each shot's measured bits after the run (the replay), and a checked variable cannot steer a gate in the same shot. `basiq -c` compiles the circuit into QISA and prints the measured bits: measurements, not checked answers.

### PHASE

`PHASE q WHERE condition` · `PHASE first TO last WHERE condition`

The qubits from first to last hold a number X (qubit `first` is the lowest bit). PHASE flips the phase of every state whose X makes the condition true, and leaves the others alone: the oracle of a quantum algorithm. In the condition, X stands for that number; any expression may stand there, such as `X = 5`, `X MOD 3 = 1` or `X * X MOD 15 = 4`. Like Z, PHASE changes no probability by itself; H gates around it make the difference visible.

```baq
10 QUBITS 3
20 H 0 TO 2
30 PHASE 0 TO 2 WHERE X = 6
40 SHOW
```

`PHASE 0 TO 2 WHERE X = 0` between H gates is Grover's diffusion. `PHASE q WHERE X = 1` on one qubit is Z. This is QISA's PHASE gate; BASIQ works out the condition for every X before the gates run. On a device PHASE becomes ordinary gates (see [Compiling to QISA](#compiling-to-qisa)). It takes up to 12 qubits, and the condition must not use a measured variable on a device.

### SEARCH

`SEARCH first TO last WHERE condition` · `SEARCH first TO last WHERE condition INTO variable`

Grover's search, QISA's QSEARCH: it finds a number X that makes the condition true. The qubits from first to last hold X (qubit `first` is the lowest bit). SEARCH puts them in equal superposition and runs the rounds of Grover's search, the oracle `PHASE ... WHERE condition` and the diffusion, as many as give the best chance: it counts the numbers that make the condition true and chooses the rounds from that. `INTO variable` then measures the qubits and checks the measured number on the condition, as QISA's QSEARCH checks its answer: the variable gets the number when it makes the condition true, and **-1 when it does not** (this shot missed). It never gets an unchecked number. Without INTO, the qubits stay for the statements that follow, and a later `MEASURE` gives what they show, unchecked.

```baq
10 QUBITS 3
20 SEARCH 0 TO 2 WHERE X = 5 INTO N
30 IF N < 0 THEN PRINT "missed" ELSE PRINT "Found: "; N
40 RUN 1000 TIMES
```

About 945 shots of 1000 find 5, and the other 55 or so print "missed": with two rounds of Grover's search over eight numbers, one shot finds the marked one with probability sin²(5θ) = 0.945, sin²θ = 1/8. When several numbers make the condition true, each comes about equally often. When none does, SEARCH stops the program with an error before anything runs (BASIQ checks every X first, classically). On a device SEARCH becomes ordinary gates, as PHASE does. It takes up to 12 qubits, and the condition must not use a measured variable on a device. [BLOCK and CALL](#block-and-call) show the same search written out step by step.

### PERIOD

`PERIOD first TO last OF expression INTO variable`

Shor's period finding, QISA's QPERIOD: it finds the period r of a function of X, the least r with f(X + r) = f(X). The qubits from first to last hold X (at least 2 of them, N = 2^n numbers). PERIOD puts them in equal superposition, writes f(X) into the phase of each state (the oracle), and runs the quantum Fourier transform, which turns the period into peaks at multiples of N / r. `INTO variable` measures the qubits and works out r from the measured number by continued fractions, checked on the function; when a shot misses (it measured 0, or a number that gives no period that passes the check), the variable gets -1.

```baq
10 QUBITS 8
20 PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R
30 IF R > 0 THEN H = 7 ^ (R / 2) MOD 15
40 IF R < 0 THEN PRINT "missed" ELSE PRINT "period "; R; ": 15 = "; GCD(H - 1, 15); " x "; GCD(H + 1, 15)
50 RUN 1000 TIMES
```

About 890 shots of 1000 find the period 4, and with it the factors of 15: 7² MOD 15 = 4, GCD(3, 15) = 3 and GCD(5, 15) = 5. That is Shor's algorithm. When the function has no period below N, PERIOD says so. On a device PERIOD becomes ordinary gates: H, the oracle as PHASE writes it (CX and RZ) and the Fourier transform (RZ and CX); the variable is worked out from the measured bits after the run. It takes up to 12 qubits, and the function must not use a measured variable on a device.

### BV

`BV first TO last WHERE condition INTO variable`

Bernstein-Vazirani, QISA's QBV: the condition is the parity of some of X's bits (plus perhaps a constant), and BV finds which bits, the hidden string s, with one query. It is H on the qubits, the oracle `PHASE ... WHERE condition`, H again, and the measurement into the variable, checked: every shot of the simulator gives s. On a device a shot whose measured string is not s (noise) gives -1.

```baq
10 QUBITS 4
20 BV 0 TO 3 WHERE ((X MOD 2) + INT(X / 4) MOD 2) MOD 2 = 1 INTO S
30 PRINT "s = "; S
40 RUN 100 TIMES
```

The condition is bit 0 of X plus bit 2 of X, mod 2, so all 100 shots print s = 5 (binary 0101). A classical program needs four questions, one for each bit. A condition that is not such a parity is refused. On a device BV becomes ordinary gates, as PHASE does; up to 12 qubits.

### MIN, COUNT, AMPEST, COLLISION, SIMON

`MIN first TO last OF f INTO V` · `COUNT first TO last WHERE condition INTO C [, E]` · `AMPEST first TO last OF g INTO M [, E]` · `COLLISION first TO last OF f INTO X, Y` · `SIMON first TO last OF f INTO S`

The rest of QISA's algorithm commands, one statement each. They run **on the simulator only**: each needs several runs with classical steps between them, or a register of precision qubits, which one circuit per RUN on a device cannot hold.

| statement | QISA | what the variable gets |
|---|---|---|
| `MIN 0 TO 4 OF (X - 11) ^ 2 INTO V` | QMIN | an X whose f(X) no further search could beat, here 11: Dürr-Høyer, Grover's search for a smaller value again and again; the least with high probability, not checked |
| `COUNT 0 TO 5 WHERE X MOD 3 = 0 INTO C [, E]` | QCOUNT | an estimate of how many X make the condition true, here about 22: quantum counting; E gets its error bound, which holds with probability at least 8/π² |
| `AMPEST 0 TO 5 OF X MOD 10 INTO M [, E]` | QAMPEST | an estimate of the mean of g(X), here about 4.3125: amplitude estimation; g whole and not negative; E as for COUNT |
| `COLLISION 0 TO 4 OF X * X MOD 17 INTO P, Q` | QCOLLISION | P < Q with f(P) = f(Q), checked: Brassard-Høyer-Tapp; -1 and -1 when 20 tries found none |
| `SIMON 0 TO 3 OF X MOD 8 INTO S` | QSIMON | the S with f(X) = f(X XOR S) for every X, here 8, checked: Simon's algorithm; -1 when the queries left more than one candidate |

```baq
10 QUBITS 6
20 MIN 0 TO 4 OF (X - 11) ^ 2 + 4 INTO V
30 COUNT 0 TO 5 WHERE X MOD 3 = 0 INTO C
40 SIMON 0 TO 3 OF X MOD 8 INTO S
50 PRINT V; " "; C; " "; S
```

MIN, COLLISION and SIMON run Grover's search or Simon's queries on the program's qubits, measure them, and put them back to 0. COUNT and AMPEST simulate the phase estimation of their precision register (n + 3 qubits) apart, and leave the qubits as they were. When COLLISION or SIMON has nothing to find, it says so.

### BLOCK and CALL

`BLOCK NAME` ... `END BLOCK` · `CALL NAME` · `CALL NAME n TIMES`

A block gives a name to a group of lines. The lines between BLOCK and END BLOCK do not run where they stand; `CALL NAME` runs them and goes on after the CALL, and `CALL NAME n TIMES` runs them n times (0 to 10000). BLOCK NAME and END BLOCK stand alone on their lines, and a block cannot stand inside another. A block may CALL other blocks. Blocks may hold any statements, but they are meant for gates: a step of an algorithm that repeats.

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

On a device, a CALL writes the block's gates into the circuit as many times as it runs. CALL cannot stand inside an IF on a measurement.

## RUN

`RUN [n [TIMES]] [ON IBM | ON SIM | ON "device"]`

Runs all lines before RUN n times, each time (each **shot**) from the start with a new register and every variable 0. It then prints a table: how often each different output of a shot came, the most frequent first. A shot that printed several lines appears as one entry with the lines joined by " / "; a shot that printed nothing appears as "(nothing printed)". After the table, the lines after RUN run once, with the variables as the last shot left them.

- RUN stands alone on its line and may come once in a program.
- Without n, RUN makes 1000 shots, or as many as `CONFIG SHOTS=n` says.
- `ON IBM` sends this RUN to IBM Quantum, `ON "ibm_marrakesh"` to that device; `ON SIM` keeps it on the simulator.
- INPUT asks in the first shot only; SHOW draws in the first shot only.

Without RUN a program runs once, like any BASIC program.

```baq
10 QUBITS 1
20 H 0
30 MEASURE 0 INTO C
40 PRINT "C = "; C
50 IF C = 1 THEN PRINT "one"
60 RUN 100 TIMES
70 PRINT "finished"
```

## CONFIG

`CONFIG [(]name=value, ...[)]`

Settings for RUN, usually on the first line. Values are names, numbers or texts in quotes.

| Setting | Meaning |
|---|---|
| `QPU` | `IBM` for IBM Quantum, `SIM` or `SIMULATOR` for the simulator (the default) |
| `KEY` | your IBM Cloud API key |
| `CRN` | the CRN of your IBM Quantum instance; it also names the region |
| `DEVICE` | the device, such as `"ibm_marrakesh"`; `"ibm_fez"` if left out |
| `SHOTS` | shots for a RUN without a number |

```basic
10 CONFIG (QPU=IBM, KEY="...", CRN="crn:v1:bluemix:public:quantum-computing:us-east:a/...::", SHOTS=4000)
```

The key goes only to IBM. See [On a real quantum computer](tutorial/11-ibm-quantum.md).

## Rules of a device

On IBM Quantum the lines before RUN become one dynamic circuit: the gates, the measurements in the middle and the gates chosen by IF on a measurement run on the chip, and what the program prints is computed afterwards for each shot from the measured bits. So that this is possible, BASIQ checks three rules before anything is sent, and names the line that breaks one:

1. **A gate depends on measurements only through IF:** `IF A = 1 THEN X 2`, `IF A <> 0 THEN Z 1`, or `IF A = 1 AND B = 0 THEN ...` on variables measured one after the other. The THEN part then holds gates only; ELSE with gates is allowed for a condition on one variable.
2. **An IF on measurements chooses gates or prints, not both, and does not jump.** PRINT and calculations with measured values are free.
3. **Qubit numbers, angles, FOR, GOTO, CALL and the condition of PHASE and SEARCH and the function of PERIOD do not depend on measurements,** and MEASURE does not stand inside an IF on a measurement.

Something must be measured before RUN. Everything else of BASIC works on a device as on the simulator, INPUT and FOR loops of gates included. Programs that break a rule still run on the simulator.

## Compiling to QISA

The **Compile to QISA** button of the [editor](https://learn.qnative.site/basiq/), and `basiq -c prog.baq -o prog.c` on a computer, translate the lines before RUN into one QISA dynamic circuit (QDCIRC), the instruction set of QNative. Each statement becomes instructions:

| BASIQ | QISA |
|---|---|
| `X Y Z H S T` | QARM_G_X, QARM_G_Y, QARM_G_Z, QARM_G_H, QARM_G_S, QARM_G_T (kinds 1 to 7) |
| `RX RY RZ` | QARM_G_RX, QARM_G_RY, QARM_G_RZ, the angle in radians |
| `CNOT`/`CX`, `CZ`, `SWAP` | QARM_G_CX, QARM_G_CZ, QARM_G_SWAP |
| `MEASURE q INTO A` | QARM_G_MEASURE into the next classical bit, named A |
| `MEASURE 0 TO 2 INTO N` | three QARM_G_MEASURE into bits named N.0, N.1, N.2 |
| `H 0 TO 2` | one gate per qubit |
| `SEARCH 0 TO 2 WHERE X = 5` | H on the qubits, then for each round the oracle and the diffusion as PHASE writes them |
| `PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R` | H on the qubits, the phase e^(2πi f(X) g) as CX and RZ (g the golden ratio), the Fourier transform with each controlled phase as RZ, CX, RZ, CX, RZ, and QARM_G_MEASURE into bits R.0 to R.7 |
| `BV 0 TO 3 WHERE ... INTO S` | H on the qubits, the oracle as PHASE writes it, H, and QARM_G_MEASURE into bits S.0 to S.3 |
| `PHASE 0 TO 2 WHERE X = 5` | the phase as QARM_G_CX and QARM_G_RZ: one RZ on the parity of each group of the qubits, with CX before and after (the exact Walsh decomposition of the phase, up to a global phase) |
| `CALL NAME n TIMES` | the block's gates, n times |
| `RESET` | QARM_G_RESET |
| `IF A = 1 THEN X 2` | QARM_G_X with the condition QARM_IF(bit of A, 1, 1) |

Loops and blocks are unrolled and expressions computed, so the circuit has numbers only. The compiled C program runs the circuit and counts what the measured variables read. Programs with INPUT cannot be compiled.

## Errors

An error stops the program and names its line: the line number if the line has one, otherwise its position in the file. The most common:

| Message | Cause |
|---|---|
| unknown statement: PRNT | a misspelled statement |
| a text in quotes has no closing " | a missing quote |
| PRINT: put ; or , between the parts | two items in PRINT without a separator |
| there is no line 99 | GOTO to a missing line |
| this line number is used twice | two lines with one number |
| line numbers must grow from top to bottom | a smaller number below a larger one |
| NEXT without FOR | a NEXT with no FOR open |
| division by zero | dividing by 0 |
| SQR of a negative number | SQR(x) with x below 0 |
| a name is longer than 15 letters | a long variable name |
| QUBITS n is needed before the first gate | a gate before QUBITS |
| qubits are numbered 0 to 1 | a qubit number outside the register |
| the simulator takes 1 to 12 qubits | QUBITS with too many qubits |
| CNOT needs two different qubits | the same qubit twice in a two-qubit gate |
| only one RUN in a program | a second RUN |
| CONFIG: QPU is IBM or SIM | an unknown QPU |
| on a device, ... | a rule of a device is broken, see [above](#rules-of-a-device) |

## Limits

- Up to 1000 lines and 32 KB of text.
- Up to 128 variables, 16 nested FOR loops and 32 INPUTs in a program with RUN.
- Up to 16 blocks, 16 CALLs inside each other; PHASE, SEARCH, PERIOD, BV, MIN, COUNT, AMPEST, COLLISION and SIMON on up to 12 qubits.
- The simulator takes up to 12 qubits; a device up to 64 qubits, 64 measurements and 2048 gates.
- RUN counts up to 64 different outputs.
- Variables are numbers; there are no text variables, arrays (DIM) or GOSUB; BLOCK and CALL take the place of subroutines.
