/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Quantag IT Solutions GmbH
 *
 * basiq: BASIQ on a computer, the interpreter and the compiler.
 *
 *   basiq prog.baq                 run it (the simulator; with CONFIG QPU=IBM on IBM Quantum)
 *   basiq -c prog.baq [-o prog.c]  compile its quantum part into a QISA dynamic circuit (QDCIRC): a C program for
 *                                  qarm-cc (or any C compiler with QNative's include/), which runs the circuit and
 *                                  counts what the measured variables read
 *   basiq --seed N ...             the same random numbers every time (for tests)
 *
 * Built with -DBASIQ_IBM, basiq_ibm.c, libcurl and libqarm (make ibm), RUN goes to IBM Quantum with the settings
 * of the program's CONFIG line: KEY, CRN, DEVICE (and URL, IAM_URL, POLL_SECONDS for a stand-in of IBM's API). */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "basiq.h"
#ifdef BASIQ_IBM
#include "basiq_ibm.h"
#endif

static void write_out(void *ctx, const char *text, int len)
{
    (void)ctx;
    fwrite(text, 1, (size_t)len, stdout);
    fflush(stdout);
}

static char *read_file(const char *path, int *len)
{
    FILE *f = strcmp(path, "-") ? fopen(path, "rb") : stdin;
    if (!f) return NULL;
    size_t cap = 4096, n = 0;
    char *s = malloc(cap);
    size_t got;
    while (s && (got = fread(s + n, 1, cap - n, f)) > 0) {
        n += got;
        if (n == cap) { cap *= 2; s = realloc(s, cap); }
    }
    if (f != stdin) fclose(f);
    *len = (int)n;
    return s;
}

#ifdef BASIQ_IBM
static void note(const char *m) { fprintf(stderr, "%s\n", m); }
/* the program's circuit on IBM Quantum: 1 and the registers, or 0 and a reason in why */
static int run_on_device(basiq *b, uint64_t *regs, int shots, char *why, size_t wlen, char *label, size_t llen)
{
    basiq_ibm o = {basiq_config(b, "KEY"), basiq_config(b, "CRN"), basiq_config(b, "DEVICE"), basiq_config(b, "URL"),
                   basiq_config(b, "IAM_URL"), strtod(basiq_config(b, "POLL_SECONDS"), NULL), note};
    if (!*o.key) { snprintf(why, wlen, "CONFIG needs your IBM Quantum API key: KEY=\"...\""); return 0; }
    if (!*o.crn) { snprintf(why, wlen, "CONFIG needs your instance: CRN=\"crn:v1:...\""); return 0; }
    int gates, qubits, clbits;
    const basiq_gate *g = basiq_circuit(b, &gates, &qubits, &clbits);
    fprintf(stderr, "Sending %d gates on %d qubits to IBM Quantum.\n", gates, qubits);
    char job[160];
    if (!basiq_ibm_run(&o, g, gates, qubits, clbits, shots, regs, job, sizeof job, why, wlen)) return 0;
    snprintf(label, llen, "IBM Quantum (%s, job %s)", *o.device ? o.device : "ibm_fez", job);
    return 1;
}
#endif

static int interpret(basiq *b)
{
    for (;;) {
        int rc = basiq_run(b);
        if (rc == BASIQ_DONE) return 0;
        if (rc == BASIQ_BUSY || rc == BASIQ_SHOW) continue;
        if (rc == BASIQ_ERROR) { fprintf(stderr, "error: %s\n", basiq_error(b)); return 1; }
        if (rc == BASIQ_INPUT) {
            char line[200];
            if (!fgets(line, sizeof line, stdin)) { fprintf(stderr, "error: INPUT: no more input\n"); return 1; }
            basiq_input(b, strtod(line, NULL));
            continue;
        }
        if (rc == BASIQ_DEVICE) {
            int shots = basiq_shots(b);
            uint64_t *regs = calloc((size_t)shots, sizeof *regs);
            char why[600] = "", label[300] = "";
#ifdef BASIQ_IBM
            int ok = run_on_device(b, regs, shots, why, sizeof why, label, sizeof label);
#else
            int ok = 0;
            snprintf(why, sizeof why, "this basiq was built without IBM Quantum (make ibm, with libcurl and libqarm of the QNative release)");
#endif
            if (ok) basiq_results(b, regs, shots, label);
            else basiq_fail(b, why);
            free(regs);
        }
    }
}

static const char *kind_name(int k)
{
    static const char *const n[] = {"", "X", "Y", "Z", "H", "S", "SDG", "T", "TDG", "SX", "RX", "RY", "RZ", "CX", "CZ",
                                    "SWAP", "CCX", "MEASURE", "RESET"};
    return k > 0 && k <= 18 ? n[k] : "?";
}

static int compile(basiq *b, const char *src_name, const char *out_name)
{
    if (basiq_compile(b) != 0) { fprintf(stderr, "error: %s\n", basiq_error(b)); return 1; }
    int gates, qubits, clbits, shots = basiq_shots(b);
    const basiq_gate *g = basiq_circuit(b, &gates, &qubits, &clbits);
    FILE *f = out_name && strcmp(out_name, "-") ? fopen(out_name, "w") : stdout;
    if (!f) { fprintf(stderr, "error: cannot write %s\n", out_name); return 1; }
    fprintf(f, "/* Made by basiq -c from %s: its quantum part as a QISA dynamic circuit (QDCIRC), %d qubits, %d gates,\n"
               " * %d measurements. Build with qarm-cc (or a C compiler and QNative's include/); on a plain CPU the\n"
               " * program simulates the circuit itself, under the Q-ARM runtime the coprocessor or IBM Quantum runs it. */\n",
            src_name, qubits, gates, clbits);
    fprintf(f, "#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include \"qarm.h\"\n\n#define SHOTS %d\n\n", shots);
    fprintf(f, "static const qarm_gate circuit[%d] = {\n", gates);
    for (int i = 0; i < gates; i++) {
        fprintf(f, "    {%d, %d, %d, %d, 0x%08xu, %.17g},", g[i].kind, g[i].q0, g[i].q1, g[i].q2, (unsigned)g[i].cond, g[i].angle);
        fprintf(f, "%*s/* %s", 4, "", kind_name(g[i].kind));
        if (g[i].kind == 17) fprintf(f, " %d INTO %s", g[i].q0, basiq_clbit_name(b, g[i].q1));
        else if (g[i].kind >= 13 && g[i].kind <= 15) fprintf(f, " %d, %d", g[i].q0, g[i].q1);
        else fprintf(f, " %d", g[i].q0);
        if (g[i].cond) {
            unsigned c = g[i].cond, lo = c & 0xff, n = (c >> 24 & 0x7f) + 1, v = c >> 8 & 0xff;
            fprintf(f, ", IF");
            for (unsigned k = 0; k < n; k++) fprintf(f, "%s %s = %u", k ? " AND" : "", basiq_clbit_name(b, (int)(lo + k)), v >> k & 1);
        }
        fprintf(f, " */\n");
    }
    fprintf(f, "};\nstatic const char *const names[%d] = {", clbits);
    for (int k = 0; k < clbits; k++) fprintf(f, "%s\"%s\"", k ? ", " : "", basiq_clbit_name(b, k));
    fprintf(f, "};\n\n");
    fprintf(f, "static int by_value(const void *a, const void *b)\n{\n"
               "    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;\n    return x < y ? -1 : x > y;\n}\n\n");
    fprintf(f, "int main(void)\n{\n    static uint64_t out[SHOTS];\n"
               "    qarm_dcircuit c = {%d, %d, %d, 0, circuit};\n"
               "    int how = qarm_drun(&c, SHOTS, out);\n"
               "    if (how < 0) { fprintf(stderr, \"the circuit was refused\\n\"); return 1; }\n"
               "    printf(\"%%d runs, %%s:\\n\", SHOTS, how == 1 ? \"on the coprocessor\" : \"simulated here\");\n"
               "    qsort(out, SHOTS, sizeof out[0], by_value);\n"
               "    for (int i = 0; i < SHOTS;) {\n"
               "        int j = i;\n        while (j < SHOTS && out[j] == out[i]) j++;\n"
               "        printf(\"  %%5d x \", j - i);\n"
               "        for (int k = 0; k < %d; k++) printf(\"%%s%%s = %%d\", k ? \"  \" : \"\", names[k], (int)(out[i] >> k & 1));\n"
               "        printf(\"\\n\");\n        i = j;\n    }\n    return 0;\n}\n",
            qubits, gates, clbits, clbits);
    if (f != stdout) fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    const char *file = NULL, *out = NULL;
    int comp = 0;
    uint64_t seed = (uint64_t)time(NULL) * 2654435761u ^ (uint64_t)clock();
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-c")) comp = 1;
        else if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoull(argv[++i], NULL, 10) + 1;
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) file = NULL, argc = 0;
        else file = argv[i];
    }
    if (!file) {
        fprintf(stderr, "usage: basiq prog.baq             run a BASIQ program\n"
                        "       basiq -c prog.baq [-o prog.c]  compile its quantum part into QISA (a C program for qarm-cc)\n"
                        "       basiq --seed N prog.baq    the same random numbers every time\n");
        return 2;
    }
    int len;
    char *text = read_file(file, &len);
    if (!text) { fprintf(stderr, "error: cannot read %s\n", file); return 1; }
    basiq *b = basiq_init(calloc(1, basiq_size()), write_out, NULL, seed);
    if (basiq_load(b, text, len) != 0) { fprintf(stderr, "error: %s\n", basiq_error(b)); return 1; }
    free(text);
    int rc = comp ? compile(b, file, out) : interpret(b);
    free(b);
    return rc;
}
