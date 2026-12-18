/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Quantag IT Solutions GmbH
 *
 * BASIQ in a browser: the core (../basiq.c) as WebAssembly, without a C library. The page (page.html) writes the
 * program into bw_text(), calls bw_load and bw_run, and answers the events; text comes out through the imported
 * function basiq_write. */
#include <stddef.h>
#include <stdint.h>
#include "basiq.h"

#define EXPORT(name) __attribute__((export_name(#name)))
__attribute__((import_module("env"), import_name("basiq_write"))) void js_write(const char *text, int len);

static _Alignas(16) unsigned char core[sizeof(void *) == 4 ? 400000 : 800000];
static char text[32768], name[32], label[400], message[600];
static uint64_t regs[100000];
static basiq *b;

static void write_text(void *ctx, const char *s, int n) { (void)ctx; js_write(s, n); }

EXPORT(bw_init) int bw_init(uint32_t lo, uint32_t hi)
{
    if (basiq_size() > sizeof core) return 0;
    b = basiq_init(core, write_text, 0, (uint64_t)hi << 32 | lo);
    return 1;
}
EXPORT(bw_text) char *bw_text(void) { return text; }
EXPORT(bw_name) char *bw_name(void) { return name; }
EXPORT(bw_label) char *bw_label(void) { return label; }
EXPORT(bw_message) char *bw_message(void) { return message; }
EXPORT(bw_regs) uint64_t *bw_regs(void) { return regs; }
EXPORT(bw_load) int bw_load(int len) { return basiq_load(b, text, len); }
EXPORT(bw_run) int bw_run(void) { return basiq_run(b); }
EXPORT(bw_compile) int bw_compile(void) { return basiq_compile(b); }
EXPORT(bw_input) void bw_input(double v) { basiq_input(b, v); }
EXPORT(bw_error) const char *bw_error(void) { return basiq_error(b); }
EXPORT(bw_config) const char *bw_config(void) { return basiq_config(b, name); }
EXPORT(bw_gates) const basiq_gate *bw_gates(void) { return basiq_circuit(b, 0, 0, 0); }
EXPORT(bw_ngates) int bw_ngates(void) { int n; basiq_circuit(b, &n, 0, 0); return n; }
EXPORT(bw_qubits) int bw_qubits(void) { int n; basiq_circuit(b, 0, &n, 0); return n; }
EXPORT(bw_clbits) int bw_clbits(void) { int n; basiq_circuit(b, 0, 0, &n); return n; }
EXPORT(bw_shots) int bw_shots(void) { return basiq_shots(b); }
EXPORT(bw_clbit_name) const char *bw_clbit_name(int k) { return basiq_clbit_name(b, k); }
EXPORT(bw_results) void bw_results(int shots) { basiq_results(b, regs, shots, label); }
EXPORT(bw_fail) void bw_fail(void) { basiq_fail(b, message); }
EXPORT(bw_show_qubit) int bw_show_qubit(void) { return basiq_show_qubit(b); }
EXPORT(bw_show_bloch) const double *bw_show_bloch(void) { return basiq_show_bloch(b); }

void *memcpy(void *to, const void *from, size_t n)
{
    unsigned char *d = to;
    const unsigned char *s = from;
    while (n--) *d++ = *s++;
    return to;
}
void *memset(void *to, int byte, size_t n)
{
    unsigned char *d = to;
    while (n--) *d++ = (unsigned char)byte;
    return to;
}
