# BASIQ, a quantum BASIC

BASIQ is classic BASIC, with `PRINT`, `INPUT`, `IF`, `FOR` and `GOTO`, plus qubits, gates and measurements. It is made
for learning: a program of ten lines shows superposition, entanglement or teleportation, and the same program runs on
a simulator or on a quantum computer of IBM Quantum. A program is one text file with the extension `.baq`.

```basic
10 QUBITS 2
20 H 0
30 CNOT 0, 1
40 MEASURE 0 INTO A
50 MEASURE 1 INTO B
60 PRINT "Alice: "; A; "  Bob: "; B
70 IF A = B THEN PRINT "Twins!"
80 RUN 1000 TIMES
```

```text
1000 runs on the simulator:
   512 x  Alice: 0  Bob: 0 / Twins!
   488 x  Alice: 1  Bob: 1 / Twins!
```

- **Try it in a browser:** [learn.qnative.site/basiq/](https://learn.qnative.site/basiq/), with examples, Bloch
  spheres and a run on IBM Quantum. Nothing to install.
- **Learn it:** [the BASIQ tutorial](https://learn.qnative.site/bq-first.html), for people who have never
  programmed and never met a qubit.
- **Look something up:** [the language reference](https://learn.qnative.site/bq-reference.html), every statement
  with its syntax and examples.
- **Here, in this repository:** [docs/](docs/README.md): [the tutorial](docs/tutorial/00-what-is-basiq.md),
  [the reference](docs/reference.md) and [the technical description](docs/technical.md) (how the core, the
  compiler and the IBM Quantum client work). They are the source of the learn pages.

## Build and run

A C compiler is all the interpreter needs:

```bash
make
./basiq examples/teleport.baq          # run a program
./basiq -c examples/teleport.baq -o teleport.c   # compile its quantum part to QISA
./basiq --seed 7 examples/coin.baq     # the same random numbers every time
```

The compiler writes the program's quantum part as one QISA dynamic circuit (QDCIRC, the open instruction set of
[QNative](https://github.com/quantag/qnative)) in a C program. Built with `include/` of this repository, it runs
the circuit on the CPU; built with `qarm-cc` of QNative, on the backend QNative is configured for.

## On IBM Quantum

One line at the top of the program sends `RUN` to IBM Quantum:

```basic
10 CONFIG QPU=IBM, KEY="your IBM Quantum API key", CRN="crn:v1:bluemix:public:quantum-computing:us-east:a/...::"
```

```bash
make ibm QNATIVE=/path/to/qnative      # needs libcurl, and libqarm of the QNative release in QNATIVE/lib/qarm
./basiq-ibm examples/teleport.baq
```

The measurements happen in the middle of the circuit, and `IF M2 = 1 THEN X 2` becomes a gate the device applies
while the qubits are still coherent (a dynamic circuit, OpenQASM 3). The client of IBM's API is
[`basiq_ibm.c`](basiq_ibm.c) here; in a browser, the same steps are in [`web/page.html`](web/page.html). IBM
accepts only circuits made of the device's own gates on qubits it connects, so one step is QNative's: libqarm's
`qarm_rt_ibm_djob` compiles the circuit for the device (layout, routing, its native gates). libqarm is a free
binary of the [QNative release](https://github.com/quantag/qnative-releases/releases/latest); in the browser it is
`web/qarm/libqarm.wasm`.

## What is here

| Path | What it is |
|---|---|
| `basiq.c`, `basiq.h` | The core: parser, interpreter, state-vector simulator (12 qubits), the rules of a device, the compiler to QDCIRC. No C library, so it runs wherever C runs, WebAssembly included |
| `basiq_main.c` | The `basiq` program |
| `basiq_ibm.c`, `basiq_ibm.h` | The IBM Quantum client (libcurl) |
| `examples/` | Coin, interference, entangled twins, the quantum penny game, teleportation, Grover's search with SEARCH (and written out with PHASE and a BLOCK), Shor's factoring of 15 with PERIOD, QISA's other algorithm commands (MIN, COUNT, AMPEST, COLLISION, SIMON), the IBM line |
| `web/` | The browser editor: `basiq_web.c` (the core as wasm), `page.html`, `build.py`; `qarm/` is QNative's libqarm for the run on IBM |
| `include/` | QNative's QISA headers, for the compiled C programs |
| `docs/` | The tutorial, the reference and the technical description, in Markdown |
| `tools/learn_pages.py` | Makes the pages of learn.qnative.site from `docs/` |
| `tests/test_basiq.py` | The tests (`make test`) |

## License

Apache License 2.0, see [LICENSE](LICENSE). `web/qarm/libqarm.wasm` is a binary of QNative under its own license,
free to use (see [NOTICE](NOTICE)).
