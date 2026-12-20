# BASIQ: technical description

How BASIQ works inside. For the language itself see [the reference](reference.md); for learning it,
[the tutorial](tutorial/00-what-is-basiq.md).

## The parts

```text
 prog.baq
    |
    v
 basiq.c  (the core: no C library, no allocation)
    |  tokenizer -> interpreter -> state-vector simulator (12 qubits)
    |                           -> recorder: the program's quantum part as a QISA dynamic circuit
    |
    +-- basiq_main.c   the basiq program: runs a file, or compiles it to C (-c)
    |      +-- basiq_ibm.c   IBM Quantum client (libcurl)  --+
    |                                                         +--> libqarm: qarm_rt_ibm_djob (compile for the device)
    +-- web/basiq_web.c  the core as WebAssembly              |
           +-- web/page.html  editor; IBM client in JS  ------+   (web/qarm/libqarm.wasm)
```

| File | What it does |
|---|---|
| `basiq.c`, `basiq.h` | The core. The host gives it one block of `basiq_size()` bytes; the core keeps everything in it |
| `basiq_main.c` | The command line: `basiq prog.baq`, `basiq -c prog.baq -o prog.c`, `--seed N` |
| `basiq_ibm.c`, `basiq_ibm.h` | The client of IBM Quantum's REST API, built with `make ibm` (`-DBASIQ_IBM`, libcurl, libqarm) |
| `web/basiq_web.c` | Exports of the core for the browser (`bw_*`); built with clang for `wasm32` without a C library |
| `web/page.html`, `web/build.py` | The editor page, and the script that makes it for a plain folder, for learn.qnative.site (`learn DIR`) and for QNative's documentation site (`site DIR`) |
| `include/` | QNative's QISA headers (`qarm.h`, `qarm_isa.h`, `qarm_rt.h`, `qarm_sv.h`): the gate layout and `qarm_drun` for compiled programs |
| `tools/learn_pages.py` | Makes the learn pages from `docs/` |

## The core

### The host interface

The host loads a program and calls `basiq_run` until it returns `BASIQ_DONE` or `BASIQ_ERROR`. The core stops on
the way for what only the host can do:

| `basiq_run` returns | The host does |
|---|---|
| `BASIQ_INPUT` | asks for a number, `basiq_input(b, value)`, calls `basiq_run` again |
| `BASIQ_SHOW` | draws `basiq_show_bloch` / `basiq_show_probs` (the core also wrote them as text) |
| `BASIQ_DEVICE` | runs `basiq_circuit()` for `basiq_shots()` shots on the device, then `basiq_results(b, registers, shots, label)`, or `basiq_fail(b, message)` |
| `BASIQ_BUSY` | nothing: 200 000 statements ran; call again (a page can draw and offer Stop in between) |

All text goes through the `write` function given to `basiq_init`. Random numbers come from a 64-bit generator
seeded by the host (`--seed`, or the time); the same seed gives the same run.

### Tokens and lines

`basiq_load` tokenizes the whole file at once (up to 32 KB, 6000 tokens, 1000 lines). Keywords are case-free.
A line may start with a number; numbered lines must grow from top to bottom, a number may appear once, and lines
run in the order they are written. `GOTO`, `THEN n` and `ELSE n` find a line by its number when they run. The
one-letter gates `H X Y Z S T` are also allowed as variable names: `X = 1` assigns, `X 0` is a gate.

Expressions are parsed by recursive descent, one function per level: `^` (right to left), unary minus,
`* / MOD`, `+ -`, comparisons, `NOT`, `AND`, `OR`. Numbers are doubles; `SIN`, `COS`, `SQR` and the printing of
numbers are the core's own (no `libm`), so the wasm and the native build print the same digits.

### Modes

A program is run in one of five modes:

| Mode | When | What gates and `MEASURE` do |
|---|---|---|
| NORMAL | no `RUN`, or after `RUN` | act on the simulator's state vector |
| BATCH | `RUN n TIMES` on the simulator | the lines before `RUN` run `n` times, each from a fresh state; outputs are counted in a table of up to 64 kinds |
| RECORD | `RUN` with `CONFIG QPU=IBM` | nothing is simulated: gates and measurements are written as a circuit |
| REPLAY | the device's results came back | the lines before `RUN` run once per shot; `MEASURE` reads that shot's bit, gates do nothing; `PRINT` builds the shot's output |
| COMPILE | `basiq -c` | like RECORD, to the end of the program |

After the table of a `RUN`, the lines after it run once, in NORMAL mode on the simulator. `INPUT` before `RUN` is
asked in the first shot only and its answer reused.

### The simulator

A state vector of `2^n` complex amplitudes for up to 12 qubits (`BASIQ_MAX_QUBITS`), in two arrays of doubles.
One-qubit gates are 2x2 matrices applied to pairs of amplitudes; `CNOT`, `CZ` and `SWAP` are permutations or
sign changes. `MEASURE` draws a result with the generator, collapses and renormalises. Angles in BASIQ are degrees.

### From a program to a dynamic circuit

In RECORD and COMPILE modes the interpreter runs the classical part as usual and writes the quantum part as
QISA's QDCIRC: an array of 16-byte gates `{kind, q0, q1, q2, cond, angle}` (`basiq_gate`, the layout of
`qarm_gate`). Each `MEASURE` takes the next classical bit and remembers the variable's name for it.

A variable is *measured* when `MEASURE` set it, or when it was computed from a measured variable. The
interpreter follows this through every expression (the `taint` flag). A measured value is not known while the
circuit is being written, so it may not decide:

- a qubit number, an angle, the number of qubits, a `FOR` loop or a `GOTO` (each is an error with its own message);
- which gates run, except as `IF A = 1 THEN gates` (or `A = 0`, `A <> 1`, and `AND` of such tests on bits
  measured one after the other). That becomes the gates' condition `QARM_IF(lo, n, value)`: the device applies
  them in the middle of the circuit, while the other qubits are still coherent. `ELSE` with gates is allowed on
  a single bit and becomes the inverse condition.

`PHASE first TO last WHERE condition` evaluates the condition for every number X the qubits can hold. The
simulator flips the signs of the marked amplitudes directly. In a circuit the phase is a diagonal
diag((-1)^f(x)) = Π_S exp(i w_S Z_S) with w_S = (π/N) Σ_x f(x) (-1)^|x∧S| (its Walsh decomposition); each factor
with w_S ≠ 0 is a CX ladder onto the highest qubit of S, an RZ(-2 w_S) and the ladder back. That is exact up to
a global phase, and gives (n-1)·2^n + 1 gates at most for n qubits. `CALL` repeats a block's lines (a stack of 16
calls); in a circuit the block's gates are written out each time.

`SEARCH first TO last WHERE condition` marks the same set and counts it (M of N = 2^n). The number of rounds k is
the one after which sin²((2k+1)θ), sin²θ = M/N, stops growing; it is found by turning the two amplitudes round by
round, without trigonometry. The statement is H on the qubits, then k times the oracle (the phase of the set) and
the diffusion (H, the phase of {0}, H), each phase as above; INTO measures the qubits as MEASURE does, then checks
the number on the set: a marked number is the answer, any other gives -1 (ISA 1.8.1, section 3.1, rule 2). The
check runs per shot, on a device in the replay, so a variable from SEARCH, PERIOD or BV is not a classical bit of
the circuit and cannot steer a gate.

`PERIOD first TO last OF f INTO v` evaluates f for every X (a ^ b MOD m exactly, by modular powers) and refuses
a function with no period below N. The oracle is the diagonal e^(2πi·frac(f(x)·g)), g = (√5 - 1)/2, so that
different values of f get different phases; written as gates like PHASE, with w_S = (1/N) Σ_x θ(x) (-1)^|x∧S|. If
f has period r, the amplitude of k after the Fourier transform, Σ_x e^(iθ(x)) e^(2πi xk/N), is non-zero only near
multiples of N/r (exactly on them when r divides N). The transform has no final swaps: bit n-1-m of k is on qubit
m. The measured k gives r from the denominators of the continued fraction of k/N and their multiples up to 4,
each checked on f, then the least divisor that is still a period; a shot with no candidate that passes, and k = 0
unless f is constant, gives -1 (a missed shot). On a device this happens in the replay, per shot.

`BV` is H, the phase of the condition, H and a measurement: exact for a condition s·X mod 2 (+c), which is
checked first (s is then known from the condition, and a measured string other than s gives -1). `MIN`, `COUNT`, `AMPEST`, `COLLISION` and `SIMON` are refused in a device program. On the simulator
MIN is Dürr-Høyer (BBHT searches for f below the best so far, budget 22.5√N + 2n²), COLLISION is
Brassard-Høyer-Tapp (a random set K of ⌈N^(1/3)⌉, then BBHT for an X outside K with a value in f(K)), SIMON
repeats H, the phase e^(2πi f g) as in PERIOD, H and a measurement (each Y has Y·S = 0) until n - 1 independent Y,
then solves over GF(2) and checks S on f; if 8n + 16 queries leave more than one candidate, or COLLISION's 20 tries
find none, the variables get -1 (not found), never a classical answer. COUNT and AMPEST sample one outcome of phase estimation of the Grover
rotation (sin²θ = M/N, or mean/2^k) with n + 3 precision bits from its exact distribution, sin²(π2^t δ) /
(2^2t sin²(πδ)), and return N sin²(πk/2^t) (or 2^k sin²(πk/2^t)); the optional second variable gets the bound
2π√(a(1-a))/2^t + π²/4^t at the estimate a, times N (or 2^k), which holds with probability at least 8/π².

An `IF` on measurements whose branches only print or compute is not written into the circuit; the replay does
it per shot. Because the replay starts each shot from the same seed, `RND` gives the same values in every shot
on a device.

### The compiler

`basiq -c prog.baq -o prog.c` records the program in COMPILE mode and writes a C file: the circuit as a
`qarm_gate` array with a comment per gate (`H 0`, `MEASURE 0 INTO A`, `X 2, IF M2 = 1`), the names of the
classical bits, and a `main` that calls `qarm_drun` and prints the counts. Built with a C compiler and `include/`
it simulates the circuit itself; built with QNative's `qarm-cc` it runs on the backend QNative is configured
for. `INPUT` cannot be compiled (the value must be in the program).

## IBM Quantum

### The command line

`make ibm QNATIVE=/path/to/qnative` builds `basiq-ibm` with `basiq_ibm.c`, libcurl and libqarm. On
`BASIQ_DEVICE` it reads the program's `CONFIG` (`KEY`, `CRN`, `DEVICE`; `SHOTS` or `RUN n TIMES` give the shots) and:

1. `POST {iam}/identity/token`: the API key becomes a bearer token;
2. `GET {api}/backends/{device}/configuration` and `/properties`;
3. `qarm_rt_ibm_djob()` of libqarm: the dynamic circuit compiled for that device (layout on its qubits, routing,
   its native gates, conditions as OpenQASM 3 `if`), as a Sampler V2 job;
4. `POST {api}/jobs`, then `GET {api}/jobs/{id}` every few seconds until it is `Completed`;
5. `GET {api}/jobs/{id}/results`: `results[0].data.c.samples`, one hex number per shot, bit k = classical bit k.

The registers go to `basiq_results`, and the table is labelled with the device and the job id. Every request
carries `Authorization: Bearer`, `Service-CRN` and `IBM-API-Version`. `{api}` is
`https://quantum.cloud.ibm.com/api/v1`, or `https://REGION.quantum.cloud.ibm.com/api/v1` for the region in the
CRN. `CONFIG URL=`, `IAM_URL=` and `POLL_SECONDS=` replace them, for a stand-in of IBM's API in tests.

### In the browser

`web/page.html` does the same five steps with `fetch`, and step 3 with `web/qarm/libqarm.wasm` (`ibmJob` of
`libqarm.js`). The key stays in the page; it goes only to IBM.

### What is open and what is not

Everything in this repository is Apache-2.0, the IBM client included. Step 3 is QNative's: transpiling for a
device is part of QNative's engine (qkernel), and BASIQ calls it through one function of libqarm, a free binary
of the [QNative release](https://github.com/quantag/qnative-releases/releases/latest). Without it, the interpreter,
the simulator and the compiler work as they are.

## The web page

`web/basiq_web.c` wraps the core in exports: `bw_init(seed)`, `bw_text()` (a buffer the page writes the program
into), `bw_load`, `bw_run`, `bw_input`, `bw_compile`, `bw_error`, `bw_gates`, `bw_ngates`, `bw_qubits`,
`bw_clbits`, `bw_shots`, `bw_clbit_name`, `bw_regs` + `bw_results`, `bw_fail`, `bw_show_qubit`, `bw_show_bloch`
and `bw_config`. Text comes out through one import, `env.basiq_write`. The wasm has no C library (the file
defines `memcpy` and `memset`).

The page runs `bw_run` in slices, draws `SHOW` as a Bloch sphere, asks `INPUT` in the page, and offers examples,
Compile and Run on IBM. With `?embed#p=PROGRAM` (the program as base64url UTF-8) it shows only the editor and its
buttons and reports its height to the parent page (`postMessage({basiqHeight})`): that is how every `baq` block
of the tutorial runs on learn.qnative.site.

`web/build.py` makes the page: `python3 web/build.py` into `web/dist/`, `learn DIR` for learn.qnative.site
(analytics only outside embeds), `site DIR` for QNative's documentation site.

## The documentation

`docs/` is the one source of the tutorial and the reference. `tools/learn_pages.py` turns each document that starts
with `<!-- learn: NAME -->` into a page of learn.qnative.site (see [the conventions](README.md#writing-these-documents)).

## Tests

`make test` (`tests/test_basiq.py`) builds with `-Wall -Wextra -Werror` and checks:

1. every example's output;
2. the language: operators, functions, `IF`, `FOR`, `GOTO`, `INPUT`, and the error messages with their lines;
3. the rules of a device: programs refused with their line and rule, and what a valid one records;
4. the compiler: the C it writes builds with `include/` and gives the same counts as the interpreter;
5. the IBM client against a stand-in HTTP server of IBM's API and a stub of `qarm_rt_ibm_djob`: token, device,
   job, polling, samples, a wrong key refused;
6. the wasm in Node.js: teleportation, `INPUT`, `SHOW`, a device run answered with registers;
7. the documentation: every `baq` program in `docs/` runs, and the learn pages are made (with Python-Markdown).

QNative's own repository builds `basiq` against the real libqarm and runs it against its IBM mock.

## Limits

| What | Limit |
|---|---|
| Source | 32 KB, 1000 lines, 6000 tokens |
| Variables | 128, names up to 15 characters |
| `FOR` nesting | 16 |
| `INPUT` statements in a `RUN` | 32 |
| Kinds of output counted by `RUN` | 64 (the rest are counted as "other") |
| Simulated qubits | 12 |
| On a device | 64 qubits, 64 measurements, 2048 gates |

Not verified yet: a run on a real IBM Quantum device, and the browser's direct requests to IBM's API (CORS).
