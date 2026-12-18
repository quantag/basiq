/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Quantag IT Solutions GmbH
 *
 * BASIQ: a small quantum BASIC for learning (docs/site/runtimes/basiq.md). Classic BASIC (LET, PRINT, INPUT, IF,
 * FOR, GOTO) with qubits, gates and measurements. A program is one .baq file.
 *
 * This is the language's core: the parser, the interpreter, a state-vector simulator, and the translation of a
 * program's quantum part into a QISA dynamic circuit (QDCIRC, docs/qarm_isa.md 5.9). It uses no C library and
 * allocates nothing: the host gives it one block of basiq_size() bytes. The same core runs in a browser
 * (WebAssembly, bindings/basiq/web), on a Flipper Zero and on a computer (bindings/basiq/basiq_main.c).
 *
 * The host loads a program and calls basiq_run until it returns BASIQ_DONE or BASIQ_ERROR. On the way the core
 * stops for what only the host can do:
 *   BASIQ_INPUT   INPUT asks for a number: basiq_input(), then basiq_run again
 *   BASIQ_SHOW    SHOW: the picture is in basiq_show_* (the core also wrote it as text)
 *   BASIQ_DEVICE  RUN ... on a device (CONFIG QPU=IBM): the circuit is in basiq_circuit(); run it, then
 *                 basiq_results() with each shot's classical register, or basiq_fail()
 *   BASIQ_BUSY    a long program: nothing to do, call basiq_run again (a page can draw in between)
 * Text goes to the write function given to basiq_init. */
#ifndef BASIQ_H
#define BASIQ_H

#include <stdint.h>

#ifndef BASIQ_MAX_QUBITS
#define BASIQ_MAX_QUBITS 12             /* simulated; a device takes up to 64 */
#endif

enum { BASIQ_DONE = 0, BASIQ_INPUT = 1, BASIQ_SHOW = 2, BASIQ_DEVICE = 3, BASIQ_BUSY = 4, BASIQ_ERROR = -1 };

/* the layout and kinds of QISA's qarm_gate (include/qarm.h): 16 bytes */
typedef struct {
    uint8_t kind, q0, q1, q2;
    uint32_t cond;                      /* QARM_IF(lo, n, v), 0: always */
    double angle;
} basiq_gate;
enum { BQ_X = 1, BQ_Y, BQ_Z, BQ_H, BQ_S, BQ_SDG, BQ_T, BQ_TDG, BQ_SX, BQ_RX, BQ_RY, BQ_RZ, BQ_CX, BQ_CZ, BQ_SWAP,
       BQ_CCX, BQ_MEASURE, BQ_RESET };

typedef struct basiq basiq;
typedef void (*basiq_write_fn)(void *ctx, const char *text, int len);

uint32_t basiq_size(void);
/* b: basiq_size() bytes, aligned to 8; seed: for measurements and RND */
basiq *basiq_init(void *b, basiq_write_fn write, void *ctx, uint64_t seed);
/* 0, or BASIQ_ERROR (basiq_error says why) */
int basiq_load(basiq *b, const char *text, int len);
int basiq_run(basiq *b);
void basiq_input(basiq *b, double value);
const char *basiq_error(const basiq *b);

/* after BASIQ_SHOW: qubit (-1: the whole register), the Bloch vector of that qubit, or 2^n probabilities */
int basiq_show_qubit(const basiq *b);
const double *basiq_show_bloch(const basiq *b);        /* x, y, z */
int basiq_show_qubits(const basiq *b);
const double *basiq_show_probs(const basiq *b);

/* after BASIQ_DEVICE: the circuit and the settings of CONFIG (QPU, DEVICE, KEY, CRN, REGION, ...; "" if not set) */
const basiq_gate *basiq_circuit(const basiq *b, int *gates, int *qubits, int *clbits);
int basiq_shots(const basiq *b);
const char *basiq_config(const basiq *b, const char *name);
/* registers[i]: shot i's classical bits (bit k = the k-th measurement); label: where it ran ("IBM Quantum, job ...") */
void basiq_results(basiq *b, const uint64_t *registers, int shots, const char *label);
void basiq_fail(basiq *b, const char *message);

/* the compiler: the whole program's quantum part as one QDCIRC, as for a device (INPUT is refused). 0 or
 * BASIQ_ERROR; then basiq_circuit, basiq_shots, and basiq_clbit_name(k): the variable of measurement k */
int basiq_compile(basiq *b);
const char *basiq_clbit_name(const basiq *b, int k);

#endif
