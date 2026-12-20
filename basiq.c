/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Quantag IT Solutions GmbH
 *
 * BASIQ's core (basiq.h): tokenizer, interpreter, state-vector simulator and the translation into QDCIRC.
 *
 * How a program runs. Without RUN, once, line by line, on the simulator: MEASURE collapses the state, and the
 * program may print and branch on what it measured as it likes. With RUN, the lines before RUN are one "shot",
 * run n times; what each shot prints is counted and shown as a table, then the lines after RUN run once.
 *
 * On a device (CONFIG QPU=IBM, or RUN ... ON IBM) the shots run in two passes:
 *   record  the lines before RUN run once with the gates written into a QDCIRC table instead of simulated.
 *           MEASURE gives each measurement the next classical bit; a variable it sets is "measured". A gate
 *           under IF on measured variables (IF A = 1 THEN X 2) becomes a conditioned gate (QARM_IF), fed forward
 *           on the device. What prints or computes with measured values is left for the second pass.
 *   replay  for each shot's classical register the lines run again with the gates skipped and MEASURE reading
 *           the register: PRINT and IF see the device's results.
 * So a gate may depend on measured bits only through such an IF; the error names the line otherwise.
 *
 * No C library: the core does its own text, numbers, sine and cosine; it needs only <stdint.h>. */
#include "basiq.h"

#ifndef BASIQ_MAX_TOKENS
#define BASIQ_MAX_TOKENS 6000
#endif
#ifndef BASIQ_MAX_LINES
#define BASIQ_MAX_LINES 1000
#endif
#ifndef BASIQ_MAX_SOURCE
#define BASIQ_MAX_SOURCE 32768
#endif
#ifndef BASIQ_MAX_GATES
#define BASIQ_MAX_GATES 2048
#endif
#define MAX_VARS 128
#define MAX_FOR 16
#define MAX_INPUTS 32
#define MAX_CLBITS 64
#define MAX_DEVICE_QUBITS 64
#define MAX_CONFIG 10
#define MAX_BLOCKS 16
#define MAX_CALLS 16
#define MAX_KINDS 64            /* distinct outputs counted by RUN */
#define POOL 6144               /* their text */
#define SHOT_TEXT 400
#define STEP_BUDGET 200000      /* statements per basiq_run before BASIQ_BUSY */
#define DIM (1u << BASIQ_MAX_QUBITS)


static const double PI_ = 3.14159265358979323846;

/* ---------- tokens ---------- */

enum { T_EOL = 1, T_END, T_NUM, T_STR, T_WORD, T_OP };
enum {
    K_NONE, K_QUBITS, K_H, K_X, K_Y, K_Z, K_S, K_T, K_RX, K_RY, K_RZ, K_CNOT, K_CX, K_CZ, K_SWAP, K_MEASURE, K_INTO,
    K_RESET, K_SHOW, K_RUN, K_TIMES, K_ON, K_CONFIG, K_LET, K_PRINT, K_INPUT, K_IF, K_THEN, K_ELSE, K_FOR, K_TO,
    K_STEP, K_NEXT, K_GOTO, K_END, K_AND, K_OR, K_NOT, K_MOD, K_RND, K_INT, K_ABS, K_SQR, K_PI, K_SIN, K_COS, K_GCD,
    K_PHASE, K_WHERE, K_BLOCK, K_CALL, K_SEARCH, K_PERIOD, K_OF, K_BV, K_MIN, K_QCOUNT, K_AMPEST, K_COLLISION, K_SIMON, K_COUNT
};
static const char *const KW[K_COUNT] = {
    "", "QUBITS", "H", "X", "Y", "Z", "S", "T", "RX", "RY", "RZ", "CNOT", "CX", "CZ", "SWAP", "MEASURE", "INTO",
    "RESET", "SHOW", "RUN", "TIMES", "ON", "CONFIG", "LET", "PRINT", "INPUT", "IF", "THEN", "ELSE", "FOR", "TO",
    "STEP", "NEXT", "GOTO", "END", "AND", "OR", "NOT", "MOD", "RND", "INT", "ABS", "SQR", "PI", "SIN", "COS", "GCD",
    "PHASE", "WHERE", "BLOCK", "CALL", "SEARCH", "PERIOD", "OF", "BV", "MIN", "COUNT", "AMPEST", "COLLISION", "SIMON"
};
/* one-letter gates may also be variables: X = 1 assigns, X 0 is a gate */
#define NAMEABLE(k) ((k) >= K_H && (k) <= K_T)

typedef struct {
    uint8_t type, kw;
    uint16_t len;
    uint32_t pos;               /* in src */
    double num;                 /* T_NUM; T_OP: the operator's code */
} tok;

enum { OP_LE = 256, OP_GE, OP_NE };

typedef struct {
    int num;                    /* the BASIC line number, or -1 */
    int src;                    /* the line in the file, from 1 */
    int tok;                    /* its first token */
} line;

typedef struct {
    char name[16];
    double v;
    int8_t measured;            /* record: set by MEASURE (clbit >= 0) or computed from measured values */
    int8_t clbit;               /* record: the classical bit MEASURE wrote, or -1 */
} var;

typedef struct { int var, body; double limit, step; } forent;
typedef struct { char name[16]; int body, end; } blockent;    /* body: its first token; end: the END of END BLOCK */
typedef struct { int ret, block, left; } callent;
typedef struct { int pc, nth; double v; } inputent;
typedef struct { uint32_t off; uint16_t len; uint32_t count; } kind;

enum { M_NORMAL, M_BATCH, M_RECORD, M_REPLAY, M_COMPILE };
enum { W_NONE, W_INPUT, W_DEVICE, W_DONE, W_ERROR };

struct basiq {
    basiq_write_fn write;
    void *ctx;
    uint64_t rng, batch_seed;
    char src[BASIQ_MAX_SOURCE];
    int srclen;
    tok toks[BASIQ_MAX_TOKENS];
    int ntok;
    line lines[BASIQ_MAX_LINES];
    int nlines;
    var vars[MAX_VARS];
    int nvars;
    forent fors[MAX_FOR];
    int nfor;
    blockent blocks[MAX_BLOCKS];
    int nblocks;
    callent calls[MAX_CALLS];
    int ncalls;
    inputent inputs[MAX_INPUTS];
    int ninputs, input_nth;
    int pc, mode, wait, pending_var, pending_input, started, col;
    int taint;                  /* set by an expression that read a measured variable (record) */
    char err[240];
    /* RUN */
    int run_tok, run_line, shots, shot, device;
    /* CONFIG */
    char cfg_name[MAX_CONFIG][12];
    char cfg_val[MAX_CONFIG][320];
    int ncfg;
    /* the simulator */
    int nq;
    double re[DIM], im[DIM], probs[DIM];
    double theta[DIM], fx[DIM]; /* PHASE, PERIOD: a diagonal's angles; PERIOD: f(X) */
    int pw;                     /* the last factor was a whole power pw_b ^ pw_e (for a ^ b MOD m) */
    double pw_b, pw_e;
    int show_q;
    double bloch[3];
    /* the circuit */
    basiq_gate gates[BASIQ_MAX_GATES];
    int ngates, rq, nclbits;
    char clname[MAX_CLBITS][16];
    uint32_t cond;              /* record: the condition of the gates being written */
    int mcount;
    uint64_t reg;               /* replay: this shot's register */
    /* RUN's table */
    char shotbuf[SHOT_TEXT];
    int shotlen;
    kind kinds[MAX_KINDS];
    int nkinds;
    uint32_t other;
    char pool[POOL];
    uint32_t poolen;
};

uint32_t basiq_size(void) { return (uint32_t)sizeof(basiq); }

/* ---------- small helpers without a C library ---------- */

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static int isdig(char c) { return c >= '0' && c <= '9'; }
static int isalp(char c) { c = up(c); return (c >= 'A' && c <= 'Z') || c == '_'; }
static void zero(void *p, uint32_t n) { char *c = p; while (n--) *c++ = 0; }
static void copy(void *d, const void *s, uint32_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; }
static int same_upper(const char *a, int n, const char *kw)
{
    int i = 0;
    for (; i < n; i++) if (!kw[i] || up(a[i]) != kw[i]) return 0;
    return kw[i] == 0;
}
static int streq_ci(const char *a, const char *b)
{
    while (*a && *b) if (up(*a++) != up(*b++)) return 0;
    return *a == *b;
}

typedef struct { char *s; int n, cap; } sbuf;
static void sb_add(sbuf *b, const char *s, int n)
{
    for (int i = 0; i < n && b->n < b->cap - 1; i++) b->s[b->n++] = s[i];
    b->s[b->n] = 0;
}
static void sb_str(sbuf *b, const char *s) { sb_add(b, s, slen(s)); }
static void sb_int(sbuf *b, long long v)
{
    char t[24];
    int n = 0;
    unsigned long long u = v < 0 ? (unsigned long long)(-(v + 1)) + 1 : (unsigned long long)v;
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) t[n++] = '-';
    while (n) sb_add(b, &t[--n], 1);
}
/* a number as BASIC prints it: whole numbers without a point, others with up to 6 significant digits */
static void sb_num(sbuf *b, double v)
{
    if (v != v) { sb_str(b, "NaN"); return; }
    if (v > 1e300 || v < -1e300) { sb_str(b, v > 0 ? "Inf" : "-Inf"); return; }
    if (v > -1e15 && v < 1e15 && v == (double)(long long)v) { sb_int(b, (long long)v); return; }
    if (v < 0) { sb_str(b, "-"); v = -v; }
    int e = 0;
    double m = v;
    while (m >= 10) { m /= 10; e++; }
    while (m < 1) { m *= 10; e--; }
    if (e < -5 || e > 14) {                                   /* 1.23457E-07 */
        long long d = (long long)(m * 100000 + 0.5);
        if (d >= 1000000) { d /= 10; e++; }
        char t[8];
        for (int i = 5; i >= 0; i--) { t[i] = (char)('0' + d % 10); d /= 10; }
        int last = 5;
        while (last > 0 && t[last] == '0') last--;
        sb_add(b, t, 1);
        if (last > 0) { sb_str(b, "."); sb_add(b, t + 1, last); }
        sb_str(b, e < 0 ? "E-" : "E+");
        if (e < 0) e = -e;
        if (e < 10) sb_str(b, "0");
        sb_int(b, e);
        return;
    }
    int dec = 5 - e;
    if (dec < 0) dec = 0;
    long long scale = 1;
    for (int i = 0; i < dec; i++) scale *= 10;
    long long n = (long long)(v * (double)scale + 0.5);
    sb_int(b, n / scale);
    long long frac = n % scale;
    if (frac && dec) {
        char t[24];
        for (int i = dec - 1; i >= 0; i--) { t[i] = (char)('0' + frac % 10); frac /= 10; }
        int last = dec - 1;
        while (last > 0 && t[last] == '0') last--;
        sb_str(b, ".");
        sb_add(b, t, last + 1);
    }
}

static double bq_floor(double x)
{
    if (x >= 9.2e18 || x <= -9.2e18 || x != x) return x;
    double t = (double)(long long)x;
    return t > x ? t - 1 : t;
}
static double bq_sqrt(double x)
{
    if (!(x > 0) || x > 1e300) return x > 1e300 ? x : 0;
    double y = x, scale = 1, r = 1;
    while (y > 4) { y /= 4; scale *= 2; }
    while (y < 0.25) { y *= 4; scale /= 2; }
    for (int k = 0; k < 7; k++) r = 0.5 * (r + y / r);
    return r * scale;
}
/* sine and cosine of x in radians, to about 1e-16, by a reduction to [-pi/4, pi/4] */
static double sin_k(double r) { double r2 = r * r; return r * (1 + r2 * (-1.0 / 6 + r2 * (1.0 / 120 + r2 * (-1.0 / 5040 + r2 * (1.0 / 362880 + r2 * (-1.0 / 39916800 + r2 * (1.0 / 6227020800.0))))))); }
static double cos_k(double r) { double r2 = r * r; return 1 + r2 * (-0.5 + r2 * (1.0 / 24 + r2 * (-1.0 / 720 + r2 * (1.0 / 40320 + r2 * (-1.0 / 3628800 + r2 * (1.0 / 479001600.0)))))); }
static void sincos_(double x, double *s, double *c)
{
    if (x > 1e9 || x < -1e9 || x != x) { *s = 0; *c = 1; return; }
    double k = bq_floor(x / (PI_ / 2) + 0.5);
    double r = (x - k * 1.57079632679489655800) - k * 6.12323399573676603587e-17;
    long long q = (long long)k & 3;
    double sr = sin_k(r), cr = cos_k(r);
    switch (q) {
    case 0: *s = sr; *c = cr; break;
    case 1: *s = cr; *c = -sr; break;
    case 2: *s = -sr; *c = -cr; break;
    default: *s = -cr; *c = sr; break;
    }
}

static uint64_t next_rand(basiq *b)
{
    b->rng ^= b->rng >> 12; b->rng ^= b->rng << 25; b->rng ^= b->rng >> 27;
    return b->rng * 2685821657736338717ull;
}
static double rand01(basiq *b) { return (double)(next_rand(b) >> 11) * (1.0 / 9007199254740992.0); }

/* ---------- output ---------- */

static void out(basiq *b, const char *s, int n)
{
    if (!n) return;
    for (int i = 0; i < n; i++) b->col = s[i] == '\n' ? 0 : b->col + 1;
    if (b->mode == M_BATCH || b->mode == M_REPLAY) {
        for (int i = 0; i < n && b->shotlen < SHOT_TEXT - 1; i++) b->shotbuf[b->shotlen++] = s[i];
        return;
    }
    if (b->mode == M_RECORD || b->mode == M_COMPILE) return;
    if (b->write) b->write(b->ctx, s, n);
}
static void out_s(basiq *b, const char *s) { out(b, s, slen(s)); }
/* text the person must see even in the middle of RUN: INPUT's question, notes */
static void say(basiq *b, const char *s)
{
    int n = slen(s);
    if (b->write) b->write(b->ctx, s, n);
}

static const line *line_of(const basiq *b, int pc)
{
    const line *best = &b->lines[0];
    for (int i = 0; i < b->nlines; i++) {
        if (b->lines[i].tok > pc) break;
        best = &b->lines[i];
    }
    return best;
}
static int fail(basiq *b, int pc, const char *what, const char *more)
{
    sbuf s = {b->err, 0, sizeof b->err};
    if (b->nlines) {
        const line *l = line_of(b, pc < 0 ? 0 : pc);
        sb_str(&s, "line ");
        sb_int(&s, l->num >= 0 ? l->num : l->src);
        sb_str(&s, ": ");
    }
    sb_str(&s, what);
    if (more) sb_str(&s, more);
    b->wait = W_ERROR;
    return BASIQ_ERROR;
}

/* ---------- loading ---------- */

basiq *basiq_init(void *mem, basiq_write_fn write, void *ctx, uint64_t seed)
{
    basiq *b = mem;
    zero(b, sizeof *b);
    b->write = write;
    b->ctx = ctx;
    b->rng = seed ? seed : 0x9e3779b97f4a7c15ull;
    b->wait = W_DONE;
    return b;
}

const char *basiq_error(const basiq *b) { return b->err; }

static int tokenize(basiq *b)
{
    const char *s = b->src;
    int i = 0, n = b->srclen, srcline = 1, linestart = 1;
    b->ntok = b->nlines = 0;
    while (1) {
        if (b->ntok >= BASIQ_MAX_TOKENS - 2) return fail(b, -1, "the program is too long", 0);
        while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r')) i++;
        tok *t = &b->toks[b->ntok];
        zero(t, sizeof *t);
        t->pos = (uint32_t)i;
        if (i >= n || s[i] == '\n') {
            if (!linestart) { t->type = T_EOL; b->ntok++; }
            if (i >= n) break;
            i++; srcline++; linestart = 1;
            continue;
        }
        if (linestart) {
            if (b->nlines >= BASIQ_MAX_LINES) return fail(b, -1, "the program has too many lines", 0);
            line *l = &b->lines[b->nlines++];
            l->num = -1; l->src = srcline; l->tok = b->ntok;
            linestart = 0;
            if (isdig(s[i])) {                                      /* a line number */
                int v = 0;
                while (i < n && isdig(s[i])) { if (v < 100000000) v = v * 10 + (s[i] - '0'); i++; }
                l->num = v;
                for (int k = 0; k < b->nlines - 1; k++)
                    if (b->lines[k].num == v) { b->nlines--; return fail(b, b->ntok, "this line number is used twice", 0); }
                for (int k = b->nlines - 2; k >= 0; k--)          /* lines run as written: numbers must grow */
                    if (b->lines[k].num >= 0) {
                        if (b->lines[k].num > v) { return fail(b, b->ntok, "line numbers must grow from top to bottom", 0); }
                        break;
                    }
                continue;
            }
        }
        char c = s[i];
        if (c == '\'' ) { while (i < n && s[i] != '\n') i++; continue; }   /* a remark */
        if (isdig(c) || (c == '.' && i + 1 < n && isdig(s[i + 1]))) {
            double v = 0, f = 0.1;
            while (i < n && isdig(s[i])) v = v * 10 + (s[i++] - '0');
            if (i < n && s[i] == '.') { i++; while (i < n && isdig(s[i])) { v += (s[i++] - '0') * f; f /= 10; } }
            if (i < n && up(s[i]) == 'E' && i + 1 < n && (isdig(s[i + 1]) || ((s[i + 1] == '-' || s[i + 1] == '+') && i + 2 < n && isdig(s[i + 2])))) {
                i++;
                int neg = s[i] == '-', e = 0;
                if (s[i] == '-' || s[i] == '+') i++;
                while (i < n && isdig(s[i])) { if (e < 400) e = e * 10 + (s[i] - '0'); i++; }
                while (e--) v = neg ? v / 10 : v * 10;
            }
            t->type = T_NUM; t->num = v; t->len = (uint16_t)(i - (int)t->pos);
        } else if (c == '"') {
            i++;
            t->pos = (uint32_t)i;
            while (i < n && s[i] != '"' && s[i] != '\n') i++;
            if (i >= n || s[i] != '"') return fail(b, b->ntok, "a text in quotes has no closing \"", 0);
            t->type = T_STR; t->len = (uint16_t)(i - (int)t->pos);
            i++;
        } else if (isalp(c)) {
            while (i < n && (isalp(s[i]) || isdig(s[i]))) i++;
            t->type = T_WORD; t->len = (uint16_t)(i - (int)t->pos);
            for (int k = 1; k < K_COUNT; k++)
                if (same_upper(s + t->pos, t->len, KW[k])) { t->kw = (uint8_t)k; break; }
            if (same_upper(s + t->pos, t->len, "REM")) {
                while (i < n && s[i] != '\n') i++;
                continue;
            }
            if (!t->kw && t->len > 15) return fail(b, b->ntok, "a name is longer than 15 letters", 0);
        } else {
            t->type = T_OP; t->len = 1; t->num = c;
            if (c == '<' && i + 1 < n && s[i + 1] == '>') { t->num = OP_NE; t->len = 2; }
            else if (c == '<' && i + 1 < n && s[i + 1] == '=') { t->num = OP_LE; t->len = 2; }
            else if (c == '>' && i + 1 < n && s[i + 1] == '=') { t->num = OP_GE; t->len = 2; }
            else if (!(c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '(' || c == ')' || c == '=' ||
                       c == '<' || c == '>' || c == ',' || c == ';' || c == ':')) {
                char m[4] = {'"', c, '"', 0};
                return fail(b, b->ntok, "this sign is not BASIQ: ", m);
            }
            i += t->len;
        }
        b->ntok++;
    }
    zero(&b->toks[b->ntok], sizeof(tok));
    b->toks[b->ntok].type = T_END;
    b->toks[b->ntok].pos = (uint32_t)n;
    return 0;
}

#define TK(i) (b->toks[(i)])
#define ISOP(i, c) (TK(i).type == T_OP && TK(i).num == (c))
#define ISKW(i, k) (TK(i).type == T_WORD && TK(i).kw == (k))
#define ENDST(i) (TK(i).type == T_EOL || TK(i).type == T_END || ISOP(i, ':') || ISKW(i, K_ELSE))

static void set_config(basiq *b, const char *name, int nlen, const char *val, int vlen)
{
    int k = 0;
    for (; k < b->ncfg; k++) if (same_upper(name, nlen, b->cfg_name[k])) break;
    if (k == b->ncfg) {
        if (b->ncfg >= MAX_CONFIG) return;
        b->ncfg++;
        for (int i = 0; i < nlen && i < 11; i++) b->cfg_name[k][i] = up(name[i]);
        b->cfg_name[k][nlen < 11 ? nlen : 11] = 0;
    }
    int n = vlen < 319 ? vlen : 319;
    copy(b->cfg_val[k], val, (uint32_t)n);
    b->cfg_val[k][n] = 0;
}
const char *basiq_config(const basiq *b, const char *name)
{
    for (int k = 0; k < b->ncfg; k++) if (streq_ci(b->cfg_name[k], name)) return b->cfg_val[k];
    return "";
}

/* CONFIG QPU=IBM, KEY="...", ... (in parentheses or not): read when the program is loaded */
static int parse_config(basiq *b, int i)
{
    i++;
    int paren = ISOP(i, '(');
    if (paren) i++;
    while (!ENDST(i) && !ISOP(i, ')')) {
        if (TK(i).type != T_WORD) return fail(b, i, "CONFIG: a setting such as QPU=IBM is expected", 0);
        const tok *name = &TK(i);
        if (!ISOP(i + 1, '=')) return fail(b, i, "CONFIG: \"=\" is expected after the name", 0);
        const tok *v = &TK(i + 2);
        char num[32];
        const char *val;
        int vlen;
        if (v->type == T_STR || v->type == T_WORD) { val = b->src + v->pos; vlen = v->len; }
        else if (v->type == T_NUM) { sbuf s = {num, 0, sizeof num}; sb_num(&s, v->num); val = num; vlen = s.n; }
        else return fail(b, i, "CONFIG: a value is expected after \"=\"", 0);
        set_config(b, b->src + name->pos, name->len, val, vlen);
        i += 3;
        if (ISOP(i, ',')) i++;
        else if (!ENDST(i) && !ISOP(i, ')')) return fail(b, i, "CONFIG: settings are separated by commas", 0);
    }
    if (paren && ISOP(i, ')')) i++;
    if (!ENDST(i)) return fail(b, i, "CONFIG: something is left at the end", 0);
    const char *qpu = basiq_config(b, "QPU");
    if (*qpu && !streq_ci(qpu, "IBM") && !streq_ci(qpu, "SIM") && !streq_ci(qpu, "SIMULATOR"))
        return fail(b, i, "CONFIG: QPU is IBM or SIM", 0);
    return 0;
}

static int is_statement_start(basiq *b, int i)
{
    if (i == 0) return 1;
    for (int k = 0; k < b->nlines; k++) if (b->lines[k].tok == i) return 1;
    const tok *p = &TK(i - 1);
    return p->type == T_EOL || (p->type == T_OP && p->num == ':') || (p->type == T_WORD && (p->kw == K_THEN || p->kw == K_ELSE));
}

int basiq_load(basiq *b, const char *text, int len)
{
    basiq_write_fn w = b->write;
    void *ctx = b->ctx;
    uint64_t rng = b->rng;
    basiq_init(b, w, ctx, rng);
    if (len < 0 || len >= BASIQ_MAX_SOURCE) return fail(b, -1, "the program is too long", 0);
    copy(b->src, text, (uint32_t)len);
    b->src[len] = 0;
    b->srclen = len;
    b->wait = W_ERROR;
    if (tokenize(b)) return BASIQ_ERROR;
    b->run_tok = b->run_line = -1;
    b->shots = 0;
    b->nblocks = 0;
    for (int i = 0, open = -1; i <= b->ntok; i++) {                   /* BLOCK NAME ... END BLOCK */
        if (i == b->ntok) {
            if (open >= 0) return fail(b, open, "BLOCK without END BLOCK", 0);
            break;
        }
        if (!is_statement_start(b, i)) continue;
        if (ISKW(i, K_BLOCK)) {
            if (open >= 0) return fail(b, i, "a BLOCK cannot stand inside another", 0);
            if (TK(i + 1).type != T_WORD || TK(i + 1).kw) return fail(b, i, "BLOCK needs a name: BLOCK GROVER", 0);
            if (!(TK(i + 2).type == T_EOL || TK(i + 2).type == T_END)) return fail(b, i, "BLOCK NAME stands alone on its line", 0);
            if (b->nblocks >= MAX_BLOCKS) return fail(b, i, "too many blocks", 0);
            blockent *k = &b->blocks[b->nblocks];
            zero(k, sizeof *k);
            for (int c = 0; c < TK(i + 1).len && c < 15; c++) k->name[c] = up(b->src[TK(i + 1).pos + c]);
            for (int j = 0; j < b->nblocks; j++)
                if (streq_ci(b->blocks[j].name, k->name)) return fail(b, i, "two blocks have the same name", 0);
            k->body = i + 2;
            open = i;
        }
        if (ISKW(i, K_END) && ISKW(i + 1, K_BLOCK)) {
            if (open < 0) return fail(b, i, "END BLOCK without BLOCK", 0);
            b->blocks[b->nblocks++].end = i;
            open = -1;
        }
    }
    for (int i = 0; i < b->ntok; i++) {
        if (!is_statement_start(b, i)) continue;
        if (ISKW(i, K_CONFIG) && parse_config(b, i)) return BASIQ_ERROR;
        if (ISKW(i, K_RUN) && !ISOP(i + 1, '=')) {
            if (b->run_tok >= 0) return fail(b, i, "only one RUN in a program", 0);
            int k = 0;
            while (k + 1 < b->nlines && b->lines[k + 1].tok <= i) k++;
            if (b->lines[k].tok != i) return fail(b, i, "RUN stands alone on its line", 0);
            b->run_tok = i;
            b->run_line = k;
            int j = i + 1;
            b->shots = 0;
            if (TK(j).type == T_NUM) {
                b->shots = (int)(TK(j).num > 1e6 ? 1e6 : TK(j).num);
                j++;
                if (ISKW(j, K_TIMES)) j++;
                if (b->shots < 1 || b->shots > 100000) return fail(b, i, "RUN: from 1 to 100000 times", 0);
            }
            if (ISKW(j, K_ON)) {
                j++;
                if (TK(j).type == T_STR) {
                    set_config(b, "DEVICE", 6, b->src + TK(j).pos, TK(j).len);
                    set_config(b, "QPU", 3, "IBM", 3);
                } else if (TK(j).type == T_WORD && (same_upper(b->src + TK(j).pos, TK(j).len, "IBM"))) {
                    set_config(b, "QPU", 3, "IBM", 3);
                } else if (TK(j).type == T_WORD && (same_upper(b->src + TK(j).pos, TK(j).len, "SIM") || same_upper(b->src + TK(j).pos, TK(j).len, "SIMULATOR"))) {
                    set_config(b, "QPU", 3, "SIM", 3);
                } else return fail(b, i, "RUN ... ON IBM, ON SIM or ON \"device name\"", 0);
                j++;
            }
            if (TK(j).type != T_EOL && TK(j).type != T_END) return fail(b, i, "RUN n TIMES [ON IBM] stands alone on its line", 0);
        }
    }
    if (!b->shots) {
        const char *s = basiq_config(b, "SHOTS");
        int v = 0;
        for (; *s && isdig(*s); s++) if (v < 1000000) v = v * 10 + (*s - '0');
        b->shots = v >= 1 && v <= 100000 ? v : 1000;
    }
    b->wait = W_DONE;
    b->started = 0;
    return 0;
}

/* ---------- variables and expressions ---------- */

static var *var_of(basiq *b, int i)
{
    const tok *t = &TK(i);
    for (int k = 0; k < b->nvars; k++)
        if (same_upper(b->src + t->pos, t->len, b->vars[k].name)) return &b->vars[k];
    if (b->nvars >= MAX_VARS) return 0;
    var *v = &b->vars[b->nvars++];
    zero(v, sizeof *v);
    for (int k = 0; k < t->len; k++) v->name[k] = up(b->src[t->pos + k]);
    v->clbit = -1;
    return v;
}
static int is_var_token(basiq *b, int i) { return TK(i).type == T_WORD && (!TK(i).kw || NAMEABLE(TK(i).kw)); }

static int expr(basiq *b, int *i, double *v);

static int primary(basiq *b, int *i, double *v)
{
    const tok *t = &TK(*i);
    if (t->type == T_NUM) { *v = t->num; (*i)++; return 0; }
    if (ISOP(*i, '(')) {
        (*i)++;
        if (expr(b, i, v)) return -1;
        if (!ISOP(*i, ')')) return fail(b, *i, "\")\" is missing", 0);
        (*i)++;
        return 0;
    }
    if (t->type == T_WORD && t->kw >= K_RND && t->kw <= K_GCD) {
        int k = t->kw;
        (*i)++;
        if (k == K_PI) { *v = PI_; return 0; }
        if (k == K_GCD) {                                       /* GCD(a, b): the greatest common divisor */
            double a, c;
            if (!ISOP(*i, '(')) return fail(b, *i, "GCD needs two values in parentheses: GCD(12, 18)", 0);
            (*i)++;
            if (expr(b, i, &a)) return -1;
            if (!ISOP(*i, ',')) return fail(b, *i, "GCD needs two values in parentheses: GCD(12, 18)", 0);
            (*i)++;
            if (expr(b, i, &c)) return -1;
            if (!ISOP(*i, ')')) return fail(b, *i, "\")\" is missing", 0);
            (*i)++;
            a = bq_floor(a < 0 ? -a : a); c = bq_floor(c < 0 ? -c : c);
            while (c > 0) { double r = a - c * bq_floor(a / c); a = c; c = r; }
            *v = a;
            return 0;
        }
        double a = 1;
        int arg = ISOP(*i, '(');
        if (arg) {
            (*i)++;
            if (expr(b, i, &a)) return -1;
            if (!ISOP(*i, ')')) return fail(b, *i, "\")\" is missing", 0);
            (*i)++;
        } else if (k != K_RND) return fail(b, *i, KW[k], " needs a value in parentheses");
        switch (k) {
        case K_RND: *v = rand01(b); if (arg && a > 1) *v = bq_floor(*v * a) + 1; break;    /* RND(6): 1 to 6 */
        case K_INT: *v = bq_floor(a); break;
        case K_ABS: *v = a < 0 ? -a : a; break;
        case K_SQR: if (a < 0) return fail(b, *i, "SQR of a negative number", 0); *v = bq_sqrt(a); break;
        case K_SIN: { double s, c; sincos_(a * PI_ / 180, &s, &c); *v = s; break; }
        case K_COS: { double s, c; sincos_(a * PI_ / 180, &s, &c); *v = c; break; }
        }
        return 0;
    }
    if (is_var_token(b, *i)) {
        var *x = var_of(b, *i);
        if (!x) return fail(b, *i, "too many variables", 0);
        *v = x->v;
        if (x->measured) b->taint = 1;
        (*i)++;
        return 0;
    }
    if (t->type == T_STR) return fail(b, *i, "a text can only be printed", 0);
    if (t->type == T_WORD) return fail(b, *i, KW[t->kw], " cannot stand in a calculation");
    return fail(b, *i, "a number or a variable is expected", 0);
}
static int power(basiq *b, int *i, double *v)
{
    if (primary(b, i, v)) return -1;
    if (ISOP(*i, '^')) {
        (*i)++;
        double e;
        if (power(b, i, &e)) return -1;
        if (e == (double)(long long)e && e >= 0 && e <= 1024) {
            double r = 1, base = *v;
            for (long long k = 0; k < (long long)e; k++) r *= *v;
            *v = r;
            if (base == (double)(long long)base && base >= 0 && base < 9007199254740992.0) {
                b->pw = 1; b->pw_b = base; b->pw_e = e;
                return 0;
            }
        } else if (e == 0.5) *v = bq_sqrt(*v);
        else return fail(b, *i, "^ takes a whole power from 0 to 1024, or 0.5", 0);
    }
    b->pw = 0;
    return 0;
}
/* a * b mod m, exact for whole numbers below 2^53 (by doubling: the core has no 128-bit numbers) */
static uint64_t mulmod_(uint64_t a, uint64_t b, uint64_t m)
{
    uint64_t r = 0;
    a %= m;
    while (b) {
        if (b & 1) { r += a; if (r >= m) r -= m; }
        a += a; if (a >= m) a -= m;
        b >>= 1;
    }
    return r;
}
static double powmod_(double base, double e, double m)
{
    uint64_t r = 1 % (uint64_t)m, a = (uint64_t)base % (uint64_t)m, k = (uint64_t)e;
    while (k) {
        if (k & 1) r = mulmod_(r, a, (uint64_t)m);
        a = mulmod_(a, a, (uint64_t)m);
        k >>= 1;
    }
    return (double)r;
}
static int unary(basiq *b, int *i, double *v)
{
    if (ISOP(*i, '-')) { (*i)++; if (unary(b, i, v)) return -1; *v = -*v; b->pw = 0; return 0; }
    if (ISOP(*i, '+')) { (*i)++; return unary(b, i, v); }
    return power(b, i, v);
}
static int term(basiq *b, int *i, double *v)
{
    if (unary(b, i, v)) return -1;
    int pw = b->pw;                     /* a ^ b MOD m is worked out exactly, as Shor's a^x mod N needs */
    double pb = b->pw_b, pe = b->pw_e;
    while (ISOP(*i, '*') || ISOP(*i, '/') || ISKW(*i, K_MOD)) {
        int op = ISKW(*i, K_MOD) ? 'M' : (int)TK(*i).num;
        (*i)++;
        double r;
        if (unary(b, i, &r)) return -1;
        if (op != '*' && r == 0) return fail(b, *i, "division by zero", 0);
        if (op == 'M' && pw && r >= 1 && r == (double)(long long)r && r < 9007199254740992.0) *v = powmod_(pb, pe, r);
        else if (op == '*') *v *= r;
        else if (op == '/') *v /= r;
        else *v = *v - r * bq_floor(*v / r);
        pw = 0;
    }
    b->pw = 0;
    return 0;
}
static int sum(basiq *b, int *i, double *v)
{
    if (term(b, i, v)) return -1;
    while (ISOP(*i, '+') || ISOP(*i, '-')) {
        int op = (int)TK(*i).num;
        (*i)++;
        double r;
        if (term(b, i, &r)) return -1;
        *v = op == '+' ? *v + r : *v - r;
    }
    return 0;
}
static int relation(basiq *b, int *i, double *v)
{
    if (sum(b, i, v)) return -1;
    if (TK(*i).type == T_OP) {
        int op = (int)TK(*i).num;
        if (op == '=' || op == '<' || op == '>' || op == OP_LE || op == OP_GE || op == OP_NE) {
            (*i)++;
            double r;
            if (sum(b, i, &r)) return -1;
            switch (op) {
            case '=': *v = *v == r; break;
            case '<': *v = *v < r; break;
            case '>': *v = *v > r; break;
            case OP_LE: *v = *v <= r; break;
            case OP_GE: *v = *v >= r; break;
            default: *v = *v != r; break;
            }
        }
    }
    return 0;
}
static int negation(basiq *b, int *i, double *v)
{
    if (ISKW(*i, K_NOT)) { (*i)++; if (negation(b, i, v)) return -1; *v = *v == 0; return 0; }
    return relation(b, i, v);
}
static int conjunction(basiq *b, int *i, double *v)
{
    if (negation(b, i, v)) return -1;
    while (ISKW(*i, K_AND)) { (*i)++; double r; if (negation(b, i, &r)) return -1; *v = *v != 0 && r != 0; }
    return 0;
}
static int expr(basiq *b, int *i, double *v)
{
    if (conjunction(b, i, v)) return -1;
    while (ISKW(*i, K_OR)) { (*i)++; double r; if (conjunction(b, i, &r)) return -1; *v = *v != 0 || r != 0; }
    return 0;
}

/* ---------- the simulator ---------- */

static void sv_reset(basiq *b, int n)
{
    b->nq = n;
    uint32_t dim = 1u << n;
    for (uint32_t k = 0; k < dim; k++) b->re[k] = b->im[k] = 0;
    b->re[0] = 1;
}
/* a 2x2 matrix (m[row][col] as re, im) on qubit q */
static void sv_1q(basiq *b, int q, const double m[8])
{
    uint32_t dim = 1u << b->nq, bit = 1u << q;
    for (uint32_t k = 0; k < dim; k++) {
        if (k & bit) continue;
        uint32_t j = k | bit;
        double ar = b->re[k], ai = b->im[k], br = b->re[j], bi = b->im[j];
        b->re[k] = m[0] * ar - m[1] * ai + m[2] * br - m[3] * bi;
        b->im[k] = m[0] * ai + m[1] * ar + m[2] * bi + m[3] * br;
        b->re[j] = m[4] * ar - m[5] * ai + m[6] * br - m[7] * bi;
        b->im[j] = m[4] * ai + m[5] * ar + m[6] * bi + m[7] * br;
    }
}
static void sv_gate(basiq *b, int kind, int q0, int q1, double a)
{
    const double r = 0.70710678118654752440;
    double s, c, m[8] = {0};
    uint32_t dim = 1u << b->nq;
    switch (kind) {
    case BQ_X: m[2] = 1; m[4] = 1; break;
    case BQ_Y: m[3] = -1; m[5] = 1; break;
    case BQ_Z: m[0] = 1; m[6] = -1; break;
    case BQ_H: m[0] = r; m[2] = r; m[4] = r; m[6] = -r; break;
    case BQ_S: m[0] = 1; m[7] = 1; break;
    case BQ_SDG: m[0] = 1; m[7] = -1; break;
    case BQ_T: m[0] = 1; m[6] = r; m[7] = r; break;
    case BQ_TDG: m[0] = 1; m[6] = r; m[7] = -r; break;
    case BQ_RX: sincos_(a / 2, &s, &c); m[0] = c; m[3] = -s; m[5] = -s; m[6] = c; break;
    case BQ_RY: sincos_(a / 2, &s, &c); m[0] = c; m[2] = -s; m[4] = s; m[6] = c; break;
    case BQ_RZ: sincos_(a / 2, &s, &c); m[0] = c; m[1] = -s; m[6] = c; m[7] = s; break;
    case BQ_CX:
        for (uint32_t k = 0; k < dim; k++)
            if ((k >> q0 & 1) && !(k >> q1 & 1)) {
                uint32_t j = k | 1u << q1;
                double t = b->re[k]; b->re[k] = b->re[j]; b->re[j] = t;
                t = b->im[k]; b->im[k] = b->im[j]; b->im[j] = t;
            }
        return;
    case BQ_CZ:
        for (uint32_t k = 0; k < dim; k++)
            if ((k >> q0 & 1) && (k >> q1 & 1)) { b->re[k] = -b->re[k]; b->im[k] = -b->im[k]; }
        return;
    case BQ_SWAP:
        for (uint32_t k = 0; k < dim; k++)
            if ((k >> q0 & 1) && !(k >> q1 & 1)) {
                uint32_t j = (k & ~(1u << q0)) | 1u << q1;
                double t = b->re[k]; b->re[k] = b->re[j]; b->re[j] = t;
                t = b->im[k]; b->im[k] = b->im[j]; b->im[j] = t;
            }
        return;
    default: return;
    }
    sv_1q(b, q0, m);
}
static int sv_measure(basiq *b, int q)
{
    uint32_t dim = 1u << b->nq;
    double p1 = 0;
    for (uint32_t k = 0; k < dim; k++) if (k >> q & 1) p1 += b->re[k] * b->re[k] + b->im[k] * b->im[k];
    int one = rand01(b) < p1;
    double norm = one ? p1 : 1 - p1;
    norm = norm > 0 ? 1 / bq_sqrt(norm) : 0;
    for (uint32_t k = 0; k < dim; k++) {
        if ((int)(k >> q & 1) == one) { b->re[k] *= norm; b->im[k] *= norm; }
        else b->re[k] = b->im[k] = 0;
    }
    return one;
}

/* ---------- RUN's table ---------- */

static void count_shot(basiq *b)
{
    int n = b->shotlen;
    while (n > 0 && (b->shotbuf[n - 1] == '\n' || b->shotbuf[n - 1] == ' ')) n--;
    for (int i = 0; i < n; i++) if (b->shotbuf[i] == '\n') b->shotbuf[i] = '\t';
    for (int k = 0; k < b->nkinds; k++) {
        kind *d = &b->kinds[k];
        if (d->len != n) continue;
        int i = 0;
        while (i < n && b->pool[d->off + (uint32_t)i] == b->shotbuf[i]) i++;
        if (i == n) { d->count++; return; }
    }
    if (b->nkinds >= MAX_KINDS || b->poolen + (uint32_t)n > POOL) { b->other++; return; }
    kind *d = &b->kinds[b->nkinds++];
    d->off = b->poolen; d->len = (uint16_t)n; d->count = 1;
    copy(b->pool + b->poolen, b->shotbuf, (uint32_t)n);
    b->poolen += (uint32_t)n;
}
static void print_table(basiq *b, const char *where)
{
    char t[480];
    sbuf s = {t, 0, sizeof t};
    sb_int(&s, b->shots);
    sb_str(&s, b->shots == 1 ? " run on " : " runs on ");
    sb_str(&s, where);
    sb_str(&s, ":\n");
    say(b, t);
    for (int pass = 0; pass < b->nkinds; pass++) {                /* most frequent first */
        int best = -1;
        for (int k = 0; k < b->nkinds; k++)
            if (b->kinds[k].count && (best < 0 || b->kinds[k].count > b->kinds[best].count)) best = k;
        if (best < 0) break;
        kind *d = &b->kinds[best];
        s.n = 0;
        int w = 1;
        for (uint32_t c = d->count; c >= 10; c /= 10) w++;
        int width = 1;
        for (int v = b->shots; v >= 10; v /= 10) width++;
        for (int k = w; k < width + 2; k++) sb_str(&s, " ");
        sb_int(&s, d->count);
        sb_str(&s, " x  ");
        for (int c = 0; c < d->len; c++) {
            if (b->pool[d->off + (uint32_t)c] == '\t') sb_str(&s, " / ");
            else sb_add(&s, b->pool + d->off + c, 1);
        }
        if (d->len) {}
        else sb_str(&s, "(nothing printed)");
        sb_str(&s, "\n");
        say(b, t);
        d->count = 0;
    }
    if (b->other) {
        s.n = 0;
        sb_str(&s, "  ");
        sb_int(&s, b->other);
        sb_str(&s, " x  (other outputs)\n");
        say(b, t);
    }
    b->col = 0;
}

/* ---------- statements ---------- */

static int qubit_arg(basiq *b, int *i, int *q)
{
    double v;
    b->taint = 0;
    int at = *i;
    if (expr(b, i, &v)) return -1;
    if (b->taint) return fail(b, at, "on a device, a qubit number cannot come from a measurement", 0);
    int limit = b->mode == M_RECORD || b->mode == M_COMPILE ? b->rq : b->nq;
    if (b->mode == M_REPLAY) limit = b->rq;
    if (limit == 0) return fail(b, at, "QUBITS n is needed before the first gate", 0);
    if (v != (double)(long long)v || v < 0 || v >= limit) {
        char m[40];
        sbuf s = {m, 0, sizeof m};
        sb_str(&s, "qubits are numbered 0 to ");
        sb_int(&s, limit - 1);
        return fail(b, at, m, 0);
    }
    *q = (int)v;
    return 0;
}
static int gate_kind(int kw)
{
    switch (kw) {
    case K_H: return BQ_H; case K_X: return BQ_X; case K_Y: return BQ_Y; case K_Z: return BQ_Z;
    case K_S: return BQ_S; case K_T: return BQ_T; case K_RX: return BQ_RX; case K_RY: return BQ_RY;
    case K_RZ: return BQ_RZ; case K_CNOT: case K_CX: return BQ_CX; case K_CZ: return BQ_CZ;
    case K_SWAP: return BQ_SWAP; default: return 0;
    }
}
static int recording(const basiq *b) { return b->mode == M_RECORD || b->mode == M_COMPILE; }

static int add_gate(basiq *b, int at, int kind, int q0, int q1, double a)
{
    if (b->ngates >= BASIQ_MAX_GATES) return fail(b, at, "the circuit has too many gates for a device", 0);
    basiq_gate *g = &b->gates[b->ngates++];
    g->kind = (uint8_t)kind; g->q0 = (uint8_t)q0; g->q1 = (uint8_t)q1; g->q2 = 0;
    g->cond = b->cond; g->angle = a;
    return 0;
}

/* a gate on the simulator, or written into the circuit, or nothing in the replay */
static int apply(basiq *b, int at, int kind, int q0, int q1, double a)
{
    if (recording(b)) return add_gate(b, at, kind, q0, q1, a);
    if (b->mode == M_REPLAY) return 0;
    sv_gate(b, kind, q0, q1, a);
    return 0;
}
/* q, or q TO last: the qubits a one-qubit statement acts on */
static int qubit_range(basiq *b, int *i, int *first, int *last)
{
    if (qubit_arg(b, i, first)) return -1;
    *last = *first;
    if (!ISKW(*i, K_TO)) return 0;
    int at = ++*i;
    if (qubit_arg(b, i, last)) return -1;
    if (*last < *first) return fail(b, at, "a range of qubits goes up: 0 TO 2", 0);
    return 0;
}

static int do_gate(basiq *b, int kw)
{
    int at = b->pc, kind = gate_kind(kw), i = b->pc + 1, q0, q1 = 0, last;
    double a = 0;
    if (qubit_range(b, &i, &q0, &last)) return -1;
    int two = kind == BQ_CX || kind == BQ_CZ || kind == BQ_SWAP;
    if (two && last != q0) return fail(b, at, KW[kw], " takes two qubits, not a range");
    if (kind == BQ_RX || kind == BQ_RY || kind == BQ_RZ) {
        if (!ISOP(i, ',')) return fail(b, i, KW[kw], " needs a qubit and an angle in degrees: RY 0, 90");
        i++;
        b->taint = 0;
        int ai = i;
        if (expr(b, &i, &a)) return -1;
        if (b->taint && recording(b)) return fail(b, ai, "on a device, an angle cannot come from a measurement", 0);
        a = a * PI_ / 180;
    } else if (two) {
        if (!ISOP(i, ',')) return fail(b, i, KW[kw], " needs two qubits: CNOT 0, 1");
        i++;
        if (qubit_arg(b, &i, &q1)) return -1;
        if (q0 == q1) return fail(b, at, KW[kw], " needs two different qubits");
    }
    if (!ENDST(i)) return fail(b, i, "something is left after the gate", 0);
    b->pc = i;
    for (int q = q0; q <= last; q++) if (apply(b, at, kind, q, q1, a)) return -1;
    return 0;
}

/* PHASE first [TO last] WHERE condition: the sign of every state whose qubits first..last hold a number X for
 * which the condition is true turns (|x> -> -|x>), QISA's PHASE gate. The condition is evaluated here for every X.
 * The simulator turns the signs; a device gets the same diagonal as gates: RZ on parities with CX ladders (its
 * exact Walsh decomposition, up to a global phase). */
static int popc(uint32_t x) { int n = 0; while (x) { n += (int)(x & 1); x >>= 1; } return n; }
static int phase_gates(basiq *b, int at, const uint32_t *set, int lo, int n, int emit)
{
    uint32_t N = 1u << n;
    int gates = 0;
    for (uint32_t S = 1; S < N; S++) {
        double w = 0;
        for (uint32_t x = 0; x < N; x++)
            if (set[x >> 5] >> (x & 31) & 1) w += (popc(x & S) & 1) ? -1 : 1;
        if (w > -1e-9 && w < 1e-9) continue;
        w *= PI_ / N;                                               /* the factor e^(i w Z_S) */
        int top = 31;
        while (!(S >> top & 1)) top--;
        gates += 2 * (popc(S) - 1) + 1;
        if (!emit) continue;
        for (int q = 0; q < top; q++) if (S >> q & 1 && add_gate(b, at, BQ_CX, lo + q, lo + top, 0)) return -1;
        if (add_gate(b, at, BQ_RZ, lo + top, 0, -2 * w)) return -1;
        for (int q = top - 1; q >= 0; q--) if (S >> q & 1 && add_gate(b, at, BQ_CX, lo + q, lo + top, 0)) return -1;
    }
    return gates;
}
static var *var_named(basiq *b, const char *name)
{
    for (int k = 0; k < b->nvars; k++) if (streq_ci(b->vars[k].name, name)) return &b->vars[k];
    if (b->nvars >= MAX_VARS) return 0;
    var *v = &b->vars[b->nvars++];
    zero(v, sizeof *v);
    copy(v->name, name, (uint32_t)slen(name) + 1);
    v->clbit = -1;
    return v;
}
#define PHASE_MAX 12
/* WHERE condition, at token *i: the set of X in 0 .. 2^n - 1 for which it is true; *i after it. what: "PHASE" */
static int where_set(basiq *b, int at, int *i, int n, uint32_t *set, const char *what)
{
    if (!ISKW(*i, K_WHERE)) return fail(b, *i, what, ": WHERE is missing, such as WHERE X = 5");
    int ci = ++*i, j = ci;
    var *x = var_named(b, "X");
    if (!x) return fail(b, at, "too many variables", 0);
    double keep = x->v, v;
    int8_t km = x->measured, kc = x->clbit;
    uint32_t N = 1u << n;
    zero(set, (1u << PHASE_MAX) / 8);
    for (uint32_t k = 0; k < N; k++) {
        x->v = (double)k; x->measured = 0;
        j = ci;
        b->taint = 0;
        if (expr(b, &j, &v)) return -1;
        if (b->taint && recording(b)) return fail(b, ci, "on a device, the condition of WHERE cannot depend on a measurement", 0);
        if (v != 0) set[k >> 5] |= 1u << (k & 31);
    }
    x->v = keep; x->measured = km; x->clbit = kc;
    *i = j;
    return 0;
}
/* the sign of the states whose qubits lo .. lo + n - 1 hold a number in set turns: on the simulator, or as gates */
static int phase_apply(basiq *b, int at, const uint32_t *set, int lo, int n)
{
    if (b->mode == M_REPLAY) return 0;
    if (recording(b)) {
        int need = phase_gates(b, at, set, lo, n, 0);
        if (b->ngates + need > BASIQ_MAX_GATES) {
            char m[100];
            sbuf s = {m, 0, sizeof m};
            sb_str(&s, "this needs ");
            sb_int(&s, need);
            sb_str(&s, " more gates, a device here takes ");
            sb_int(&s, BASIQ_MAX_GATES);
            return fail(b, at, m, 0);
        }
        return phase_gates(b, at, set, lo, n, 1) < 0 ? -1 : 0;
    }
    uint32_t dim = 1u << b->nq, mask = (1u << n) - 1;
    for (uint32_t k = 0; k < dim; k++) {
        uint32_t xv = k >> lo & mask;
        if (set[xv >> 5] >> (xv & 31) & 1) { b->re[k] = -b->re[k]; b->im[k] = -b->im[k]; }
    }
    return 0;
}
static int do_phase(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, hi;
    if (qubit_range(b, &i, &lo, &hi)) return -1;
    int n = hi - lo + 1;
    if (n > PHASE_MAX) return fail(b, at, "PHASE takes up to 12 qubits", 0);
    uint32_t set[(1u << PHASE_MAX) / 32];
    if (where_set(b, at, &i, n, set, "PHASE 0 TO 2 WHERE X = 5")) return -1;
    if (!ENDST(i)) return fail(b, i, "something is left after PHASE", 0);
    b->pc = i;
    return phase_apply(b, at, set, lo, n);
}

/* a diagonal: |x> -> e^(i theta[x]) |x> on qubits lo .. lo + n - 1, on the simulator or as gates (RZ on parities
 * with CX ladders: the exact Walsh decomposition, up to a global phase), as phase_gates does for signs */
static int diag_gates(basiq *b, int at, const double *theta, int lo, int n, int emit)
{
    uint32_t N = 1u << n;
    int gates = 0;
    for (uint32_t S = 1; S < N; S++) {
        double w = 0;
        for (uint32_t x = 0; x < N; x++) w += (popc(x & S) & 1) ? -theta[x] : theta[x];
        w /= N;                                                     /* the factor e^(i w Z_S) */
        if (w > -1e-12 && w < 1e-12) continue;
        int top = 31;
        while (!(S >> top & 1)) top--;
        gates += 2 * (popc(S) - 1) + 1;
        if (!emit) continue;
        for (int q = 0; q < top; q++) if (S >> q & 1 && add_gate(b, at, BQ_CX, lo + q, lo + top, 0)) return -1;
        if (add_gate(b, at, BQ_RZ, lo + top, 0, -2 * w)) return -1;
        for (int q = top - 1; q >= 0; q--) if (S >> q & 1 && add_gate(b, at, BQ_CX, lo + q, lo + top, 0)) return -1;
    }
    return gates;
}
static int too_many(basiq *b, int at, int need)
{
    char m[100];
    sbuf s = {m, 0, sizeof m};
    sb_str(&s, "this needs ");
    sb_int(&s, need);
    sb_str(&s, " more gates, a device here takes ");
    sb_int(&s, BASIQ_MAX_GATES);
    return fail(b, at, m, 0);
}
static int diag_apply(basiq *b, int at, const double *theta, int lo, int n)
{
    if (b->mode == M_REPLAY) return 0;
    if (recording(b)) {
        int need = diag_gates(b, at, theta, lo, n, 0);
        if (b->ngates + need > BASIQ_MAX_GATES) return too_many(b, at, need);
        return diag_gates(b, at, theta, lo, n, 1) < 0 ? -1 : 0;
    }
    uint32_t dim = 1u << b->nq, mask = (1u << n) - 1;
    for (uint32_t k = 0; k < dim; k++) {
        double s, c, re = b->re[k], im = b->im[k];
        sincos_(theta[k >> lo & mask], &s, &c);
        b->re[k] = re * c - im * s;
        b->im[k] = re * s + im * c;
    }
    return 0;
}
/* the controlled phase |11> -> e^(i a) |11>, from the gates every device has (up to a global phase) */
static int cphase(basiq *b, int at, int c, int t, double a)
{
    if (apply(b, at, BQ_RZ, t, 0, a / 2) || apply(b, at, BQ_CX, c, t, 0) || apply(b, at, BQ_RZ, t, 0, -a / 2) ||
        apply(b, at, BQ_CX, c, t, 0) || apply(b, at, BQ_RZ, c, 0, a / 2)) return -1;
    return 0;
}
/* the quantum Fourier transform on qubits lo .. lo + n - 1 (lo + n - 1 the highest bit), without the final swaps:
 * the result's bit n - 1 - m is on qubit lo + m */
static int qft(basiq *b, int at, int lo, int n)
{
    for (int j = n - 1; j >= 0; j--) {
        if (apply(b, at, BQ_H, lo + j, 0, 0)) return -1;
        for (int k = j - 1; k >= 0; k--) {
            double a = PI_;
            for (int e = 0; e < j - k; e++) a /= 2;
            if (cphase(b, at, lo + k, lo + j, a)) return -1;
        }
    }
    return 0;
}
/* OF expression: f(X) for every X in 0 .. 2^n - 1 into b->fx; *i after it */
static int of_table(basiq *b, int at, int *i, int n, const char *what)
{
    if (!ISKW(*i, K_OF)) return fail(b, *i, what, ": OF is missing, such as OF 7 ^ X MOD 15");
    int ci = ++*i, j = ci;
    var *x = var_named(b, "X");
    if (!x) return fail(b, at, "too many variables", 0);
    double keep = x->v, v;
    int8_t km = x->measured, kc = x->clbit;
    for (uint32_t k = 0; k < (1u << n); k++) {
        x->v = (double)k; x->measured = 0;
        j = ci;
        b->taint = 0;
        if (expr(b, &j, &v)) return -1;
        if (b->taint && recording(b)) return fail(b, ci, "on a device, the function after OF cannot depend on a measurement", 0);
        b->fx[k] = v;
    }
    x->v = keep; x->measured = km; x->clbit = kc;
    *i = j;
    return 0;
}
/* r is a period of f on 0 .. N - 1: f(x + r) = f(x) wherever x + r < N */
static int is_period(const basiq *b, uint32_t r, uint32_t N)
{
    if (r == 0 || r >= N) return 0;
    for (uint32_t x = 0; x + r < N; x++) if (b->fx[x] != b->fx[x + r]) return 0;
    return 1;
}
/* the period that a measured k (k / N near j / r) gives: the denominators of k / N's continued fraction, and their
 * small multiples (up to 4 times), are tried on f; 0 when none is a period or k = 0 (this shot failed) */
static uint32_t period_from(const basiq *b, uint32_t k, uint32_t N)
{
    uint32_t best = 0, p = k, q = N, h0 = 0, h1 = 1;           /* convergent denominators h */
    if (k == 0) return is_period(b, 1, N) ? 1 : 0;              /* k = 0 says nothing, unless f is constant */
    for (int round = 0; round < 64; round++) {
        for (uint32_t m = 1; m <= 4; m++) {
            uint32_t r = h1 * m;
            if (r < N && is_period(b, r, N) && (!best || r < best)) best = r;
        }
        if (q == 0 || p == 0) break;
        uint32_t a = q / p, t = q - a * p;                      /* N / k = a + t / k */
        uint32_t h2 = a * h1 + h0;
        if (h2 >= N) break;
        h0 = h1; h1 = h2; q = p; p = t;
    }
    for (uint32_t d = 1; d < best; d++)                         /* the least: a divisor of a period may be one */
        if (best % d == 0 && is_period(b, d, N)) return d;
    return best;
}

/* PERIOD first TO last OF expression INTO variable: Shor's period finding, QISA's QPERIOD, for the function f(X)
 * of the numbers X that qubits first..last hold (N = 2^n of them). The qubits are put in equal superposition (H),
 * the oracle writes f(X) as a phase (e^(2 pi i f(X) g), g the golden ratio, so that different values get different
 * phases), and the quantum Fourier transform turns the period r into peaks at multiples of N / r. The measured k
 * gives r by continued fractions, checked on f; the variable gets r, or -1 when this shot missed. a ^ b MOD m is
 * worked out exactly, so OF 7 ^ X MOD 15 is Shor's order finding for 15. */
static int do_period(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, hi;
    if (qubit_range(b, &i, &lo, &hi)) return -1;
    int n = hi - lo + 1;
    if (n < 2) return fail(b, at, "PERIOD takes at least 2 qubits: PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R", 0);
    if (n > PHASE_MAX) return fail(b, at, "PERIOD takes up to 12 qubits", 0);
    uint32_t N = 1u << n;
    if (of_table(b, at, &i, n, "PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R")) return -1;
    if (!ISKW(i, K_INTO)) return fail(b, i, "PERIOD needs INTO and a variable for the period: INTO R", 0);
    int into = ++i;
    if (!is_var_token(b, i)) return fail(b, i, "a variable is expected after INTO", 0);
    i++;
    if (!ENDST(i)) return fail(b, i, "something is left after PERIOD", 0);
    if (recording(b) && b->cond) return fail(b, at, "on a device, PERIOD cannot depend on a measurement", 0);
    uint32_t r0 = 1;
    while (r0 < N && !is_period(b, r0, N)) r0++;
    if (r0 >= N) {
        char m[80];
        sbuf s = {m, 0, sizeof m};
        sb_str(&s, "PERIOD: the function has no period below ");
        sb_int(&s, (int)N);
        return fail(b, at, m, 0);
    }
    const double g = 0.61803398874989484820;
    for (uint32_t k = 0; k < N; k++) {
        double t = b->fx[k] * g;
        t -= bq_floor(t);
        b->theta[k] = 2 * PI_ * t;
    }
    for (int q = lo; q <= hi; q++) if (apply(b, at, BQ_H, q, 0, 0)) return -1;
    if (diag_apply(b, at, b->theta, lo, n) || qft(b, at, lo, n)) return -1;
    var *v = var_of(b, into);
    if (!v) return fail(b, into, "too many variables", 0);
    b->pc = i;
    if (recording(b)) {
        if (b->nclbits + n > MAX_CLBITS) return fail(b, at, "a device takes up to 64 measurements", 0);
        for (int k = 0; k < n; k++) {
            int c = b->nclbits++;
            sbuf s = {b->clname[c], 0, 16};
            int nl = slen(v->name);
            sb_add(&s, v->name, nl > 12 ? 12 : nl); sb_str(&s, "."); sb_int(&s, k);
            b->clname[c][s.n < 16 ? s.n : 15] = 0;
            if (add_gate(b, at, BQ_MEASURE, lo + k, c, 0)) return -1;
        }
        v->measured = 1; v->clbit = -1; v->v = 0;
        return 0;
    }
    uint32_t k = 0;
    for (int m = 0; m < n; m++) {
        int bit = b->mode == M_REPLAY ? (int)(b->reg >> b->mcount++ & 1) : sv_measure(b, lo + m);
        k |= (uint32_t)bit << (n - 1 - m);
    }
    uint32_t r = period_from(b, k, N);                         /* checked on f; 0: this shot missed */
    v->v = r ? (double)r : -1;
    return 0;
}

/* the Grover rounds that make the chance of a marked number highest: each round turns the state by the same angle
 * towards the marked ones (M of N), so count the rounds while the chance still grows */
static int grover_rounds(uint32_t marked, uint32_t N)
{
    if (marked == 0 || marked == N) return 0;
    double M = (double)marked, n = (double)N;
    double a = bq_sqrt(M / n), u = bq_sqrt((n - M) / n), c = 1 - 2 * M / n, s = 2 * bq_sqrt(M * (n - M)) / n;
    int k = 0;
    for (; k < 1000; k++) {
        double a2 = c * a + s * u, u2 = c * u - s * a;
        if (a2 * a2 <= a * a + 1e-12) break;
        a = a2; u = u2;
    }
    return k;
}

/* INTO variable after SEARCH or BV: MEASURE lo TO lo + n - 1 INTO variable, then the check of QISA's instruction on
 * the measured number (docs/qarm_isa.md 3.1, rule 2): a number that passes is the answer, a shot that missed gives
 * -1 ("not found"), never an unchecked number. ok: the numbers that pass. On a device the variable is worked out
 * from the measured bits after the run, so it cannot steer a gate (IF on it) in the same shot. */
static int measure_into(basiq *b, int at, int into, int lo, int n, const uint32_t *ok)
{
    var *v = var_of(b, into);
    if (!v) return fail(b, into, "too many variables", 0);
    if (recording(b)) {
        if (b->nclbits + n > MAX_CLBITS) return fail(b, at, "a device takes up to 64 measurements", 0);
        for (int k = 0; k < n; k++) {
            int c = b->nclbits++;
            sbuf s = {b->clname[c], 0, 16};
            int nl = slen(v->name);
            if (n == 1) sb_str(&s, v->name);
            else { sb_add(&s, v->name, nl > 12 ? 12 : nl); sb_str(&s, "."); sb_int(&s, k); }
            b->clname[c][s.n < 16 ? s.n : 15] = 0;
            if (add_gate(b, at, BQ_MEASURE, lo + k, c, 0)) return -1;
        }
        v->measured = 1; v->clbit = -1; v->v = 0;
        return 0;
    }
    uint32_t r = 0;
    for (int k = 0; k < n; k++) {
        int bit = b->mode == M_REPLAY ? (int)(b->reg >> b->mcount++ & 1) : sv_measure(b, lo + k);
        r |= (uint32_t)bit << k;
    }
    v->v = ok[r >> 5] >> (r & 31) & 1 ? (double)r : -1;
    return 0;
}

/* BV first TO last WHERE condition INTO variable: Bernstein-Vazirani, QISA's QBV. The condition is s.X mod 2 (plus
 * perhaps a constant) for a hidden string s; H on the qubits, the oracle (PHASE WHERE condition), H again, and the
 * measurement gives s in one query, every shot. A condition of any other kind is refused: no s fits it. */
static int do_bv(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, hi;
    if (qubit_range(b, &i, &lo, &hi)) return -1;
    int n = hi - lo + 1;
    if (n > PHASE_MAX) return fail(b, at, "BV takes up to 12 qubits", 0);
    uint32_t set[(1u << PHASE_MAX) / 32], N = 1u << n, c, s = 0;
    if (where_set(b, at, &i, n, set, "BV 0 TO 3 WHERE ...")) return -1;
    c = set[0] & 1;
    for (int q = 0; q < n; q++) s |= ((set[(1u << q) >> 5] >> ((1u << q) & 31) & 1) ^ c) << q;
    for (uint32_t x = 0; x < N; x++)
        if ((set[x >> 5] >> (x & 31) & 1) != ((uint32_t)(popc(x & s) & 1) ^ c))
            return fail(b, at, "BV: the condition is not the parity of some of X's bits, such as (X MOD 2 + INT(X / 4)) MOD 2 = 1", 0);
    if (!ISKW(i, K_INTO)) return fail(b, i, "BV needs INTO and a variable for the hidden string: INTO S", 0);
    int into = ++i;
    if (!is_var_token(b, i)) return fail(b, i, "a variable is expected after INTO", 0);
    i++;
    if (!ENDST(i)) return fail(b, i, "something is left after BV", 0);
    if (recording(b) && b->cond) return fail(b, at, "on a device, BV cannot depend on a measurement", 0);
    for (int q = lo; q <= hi; q++) if (apply(b, at, BQ_H, q, 0, 0)) return -1;
    if (phase_apply(b, at, set, lo, n)) return -1;
    for (int q = lo; q <= hi; q++) if (apply(b, at, BQ_H, q, 0, 0)) return -1;
    b->pc = i;
    zero(set, sizeof set);                                     /* QBV's check: the measured s is f's own string */
    set[s >> 5] |= 1u << (s & 31);
    return measure_into(b, at, into, lo, n, set);
}

/* ---------- MIN, COUNT, AMPEST, COLLISION, SIMON: on the simulator only ----------
 * Each of these needs several runs with classical choices between them (minimum finding, collision finding,
 * Simon's equations), or a register of precision qubits (counting, amplitude estimation), so a device program of
 * BASIQ, one circuit per RUN, cannot hold them. The simulator runs them on the program's qubits. */
static int sim_only(basiq *b, int at, const char *what)
{
    if (!recording(b)) return 0;
    char m[160];
    sbuf s = {m, 0, sizeof m};
    sb_str(&s, what);
    sb_str(&s, " runs on the simulator only: it needs several runs with classical steps between them");
    return fail(b, at, m, 0);
}
/* the qubits lo .. lo + n - 1, measured as x, back to 0 */
static void reg_zero(basiq *b, int lo, int n, uint32_t x)
{
    for (int q = 0; q < n; q++) if (x >> q & 1) sv_gate(b, BQ_X, lo + q, 0, 0);
}
static uint32_t reg_measure(basiq *b, int lo, int n)
{
    uint32_t x = 0;
    for (int q = 0; q < n; q++) x |= (uint32_t)sv_measure(b, lo + q) << q;
    return x;
}
/* one Grover run with k rounds for the set, on the qubits (from 0), measured: x; the qubits are back at 0 */
static uint32_t grover_run(basiq *b, int at, const uint32_t *set, int lo, int n, int k, int *queries)
{
    static const uint32_t zero_set[(1u << PHASE_MAX) / 32] = {1};
    for (int q = lo; q < lo + n; q++) sv_gate(b, BQ_H, q, 0, 0);
    for (int r = 0; r < k; r++) {
        phase_apply(b, at, set, lo, n);
        for (int q = lo; q < lo + n; q++) sv_gate(b, BQ_H, q, 0, 0);
        phase_apply(b, at, zero_set, lo, n);
        for (int q = lo; q < lo + n; q++) sv_gate(b, BQ_H, q, 0, 0);
    }
    *queries += k;
    uint32_t x = reg_measure(b, lo, n);
    reg_zero(b, lo, n, x);
    return x;
}
#define INSET(set, x) ((set)[(x) >> 5] >> ((x) & 31) & 1)
/* Boyer-Brassard-Hoyer-Tapp: Grover's search without knowing how many are marked; 1 and *x, or 0 within the budget */
static int bbht(basiq *b, int at, const uint32_t *set, int lo, int n, uint32_t *x, int *queries, int budget)
{
    double m = 1, top = bq_sqrt((double)(1u << n));
    while (*queries < budget) {
        int k = (int)(rand01(b) * m);
        *x = grover_run(b, at, set, lo, n, k, queries);
        if (INSET(set, *x)) return 1;
        m = m * 6 / 5 < top ? m * 6 / 5 : top;
        if (k == 0) (*queries)++;                    /* a measurement of the plain superposition counts as a look */
    }
    return 0;
}
/* qubits first TO last, then OF expression (into b->fx) or WHERE condition (into set); the end: INTO and n vars */
static int alg_head(basiq *b, int *i, int *lo, int *n, const char *what, const char *example)
{
    int at = b->pc, hi;
    if (qubit_range(b, i, lo, &hi)) return -1;
    *n = hi - *lo + 1;
    if (*n > PHASE_MAX) {
        char m[60];
        sbuf s = {m, 0, sizeof m};
        sb_str(&s, what);
        sb_str(&s, " takes up to 12 qubits");
        return fail(b, at, m, 0);
    }
    (void)example;
    return 0;
}
/* count 2: two variables; 1: one; -2: one, and a second if a comma follows (vars[1] = -1 without it) */
static int alg_into(basiq *b, int *i, int *vars, int count, const char *what)
{
    if (!ISKW(*i, K_INTO)) return fail(b, *i, what, count == 2 ? " needs INTO and two variables: INTO X, Y" : " needs INTO and a variable: INTO V");
    (*i)++;
    if (count < 0) {
        vars[1] = -1;
        count = ISOP(*i + 1, ',') ? 2 : 1;
    }
    for (int k = 0; k < count; k++) {
        if (k) { if (!ISOP(*i, ',')) return fail(b, *i, what, " needs INTO and two variables: INTO X, Y"); (*i)++; }
        if (!is_var_token(b, *i)) return fail(b, *i, "a variable is expected after INTO", 0);
        vars[k] = (*i)++;
    }
    if (!ENDST(*i)) return fail(b, *i, "something is left after ", what);
    return 0;
}
static int set_var(basiq *b, int tokn, double value)
{
    var *v = var_of(b, tokn);
    if (!v) return fail(b, tokn, "too many variables", 0);
    v->v = value; v->measured = 0;
    return 0;
}

/* MIN first TO last OF f INTO V: Durr-Hoyer minimum finding, QISA's QMIN: V gets the X with the least f(X). From a
 * random X, Grover's search (BBHT) looks for an X with a smaller f, again and again. */
static int do_min(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, n, v;
    if (alg_head(b, &i, &lo, &n, "MIN", "") || of_table(b, at, &i, n, "MIN 0 TO 4 OF (X - 11) ^ 2 INTO V") ||
        alg_into(b, &i, &v, 1, "MIN") || sim_only(b, at, "MIN")) return -1;
    b->pc = i;
    if (b->mode == M_REPLAY) return 0;
    uint32_t N = 1u << n, y = (uint32_t)(rand01(b) * N), set[(1u << PHASE_MAX) / 32];
    int queries = 0, budget = (int)(22.5 * bq_sqrt((double)N)) + 1 + 2 * n * n;
    for (;;) {
        uint32_t marked = 0, x;
        zero(set, sizeof set);
        for (uint32_t k = 0; k < N; k++) if (b->fx[k] < b->fx[y]) { set[k >> 5] |= 1u << (k & 31); marked++; }
        if (!marked || !bbht(b, at, set, lo, n, &x, &queries, budget)) break;
        y = x;
    }
    return set_var(b, v, (double)y);
}

/* the phase estimation of a rotation by 2 theta, sin^2 theta = a, with t precision bits: one sampled outcome, as
 * the quantum Fourier transform of the precision register gives it; the estimate of a back */
static double qpe_sample(basiq *b, double a, int t)
{
    double theta = 0, T = (double)(1u << t), u = rand01(b), acc = 0, sq = bq_sqrt(a);
    /* theta = asin(sqrt a), by bisection (the core has sine, not arcsine) */
    double lo_ = 0, hi_ = PI_ / 2;
    for (int k = 0; k < 60; k++) { double mid = (lo_ + hi_) / 2, s, c; sincos_(mid, &s, &c); if (s < sq) lo_ = mid; else hi_ = mid; }
    theta = (lo_ + hi_) / 2;
    double w = rand01(b) < 0.5 ? theta / PI_ : 1 - theta / PI_;           /* the two eigenphases, half each */
    uint32_t pick = 0;
    for (uint32_t k = 0; k < (1u << t); k++) {
        double d = w - (double)k / T, s1, c1, s2, c2, p;
        sincos_(PI_ * T * d, &s1, &c1);
        sincos_(PI_ * d, &s2, &c2);
        p = s2 * s2 < 1e-24 ? 1 : (s1 * s1) / (T * T * s2 * s2);
        acc += p;
        pick = k;
        if (acc >= u) break;
    }
    double s, c;
    sincos_(PI_ * (double)pick / T, &s, &c);
    return s * s;
}

/* the error bound of amplitude estimation with t precision qubits around the estimate a: |a~ - a| <= 2 pi
 * sqrt(a (1 - a)) / 2^t + pi^2 / 4^t, with probability >= 8 / pi^2 (Brassard, Hoyer, Mosca, Tapp) */
static double qpe_bound(double a, int t)
{
    double T = (double)(1u << t);
    if (a < 0) a = 0;
    if (a > 1) a = 1;
    return 2 * PI_ * bq_sqrt(a * (1 - a)) / T + PI_ * PI_ / (T * T);
}

/* COUNT first TO last WHERE condition INTO C: quantum counting, QISA's QCOUNT: about how many X make the condition
 * true, from the phase estimation of the Grover step with n + 3 precision qubits (simulated apart) */
static int do_count(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, n, v[2];
    uint32_t set[(1u << PHASE_MAX) / 32];
    if (alg_head(b, &i, &lo, &n, "COUNT", "") || where_set(b, at, &i, n, set, "COUNT 0 TO 5 WHERE X MOD 3 = 0 INTO C") ||
        alg_into(b, &i, v, -2, "COUNT") || sim_only(b, at, "COUNT")) return -1;
    b->pc = i;
    if (b->mode == M_REPLAY) return 0;
    uint32_t N = 1u << n, M = 0;
    for (uint32_t k = 0; k < N; k++) M += INSET(set, k);
    int t = n + 3 > 14 ? 14 : n + 3;
    double est = qpe_sample(b, (double)M / N, t) * N;
    if (set_var(b, v[0], bq_floor(est + 0.5))) return -1;
    return v[1] < 0 ? 0 : set_var(b, v[1], qpe_bound(est / N, t) * N);
}

/* AMPEST first TO last OF g INTO M: amplitude estimation, QISA's QAMPEST: about the mean of g(X), g whole and not
 * negative, from the phase estimation of the amplitude mean / 2^k (k the bits g's largest value needs) */
static int do_ampest(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, n, v[2];
    if (alg_head(b, &i, &lo, &n, "AMPEST", "") || of_table(b, at, &i, n, "AMPEST 0 TO 5 OF X MOD 10 INTO M") ||
        alg_into(b, &i, v, -2, "AMPEST") || sim_only(b, at, "AMPEST")) return -1;
    b->pc = i;
    if (b->mode == M_REPLAY) return 0;
    uint32_t N = 1u << n;
    double sum = 0, top = 0;
    for (uint32_t k = 0; k < N; k++) {
        if (b->fx[k] < 0 || b->fx[k] != bq_floor(b->fx[k])) return fail(b, at, "AMPEST: g must be a whole number, not negative, for every X", 0);
        sum += b->fx[k];
        if (b->fx[k] > top) top = b->fx[k];
    }
    double K = 2;
    while (K <= top) K *= 2;
    int t = n + 3 > 14 ? 14 : n + 3;
    double a = qpe_sample(b, sum / N / K, t);
    if (set_var(b, v[0], a * K)) return -1;
    return v[1] < 0 ? 0 : set_var(b, v[1], qpe_bound(a, t) * K);
}

/* COLLISION first TO last OF f INTO X, Y: Brassard-Hoyer-Tapp, QISA's QCOLLISION: X < Y with f(X) = f(Y). f is
 * read on a random set of about N^(1/3) numbers, then Grover's search finds another number with one of their values */
static int do_collision(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, n, v[2];
    if (alg_head(b, &i, &lo, &n, "COLLISION", "") || of_table(b, at, &i, n, "COLLISION 0 TO 4 OF X * X MOD 17 INTO X, Y") ||
        alg_into(b, &i, v, 2, "COLLISION") || sim_only(b, at, "COLLISION")) return -1;
    b->pc = i;
    if (b->mode == M_REPLAY) return 0;
    uint32_t N = 1u << n, k = 1, set[(1u << PHASE_MAX) / 32], inK[(1u << PHASE_MAX) / 32];
    while (k * k * k < N) k++;
    int any = 0;
    for (uint32_t x = 0; x < N && !any; x++) for (uint32_t y = x + 1; y < N && !any; y++) any = b->fx[x] == b->fx[y];
    if (!any) {
        char m[80];
        sbuf s = {m, 0, sizeof m};
        sb_str(&s, "COLLISION: no two X from 0 to ");
        sb_int(&s, (int)N - 1);
        sb_str(&s, " have the same value");
        return fail(b, at, m, 0);
    }
    for (int tries = 0; tries < 20; tries++) {
        uint32_t K[64], nk = 0, x;
        zero(inK, sizeof inK);
        while (nk < k && nk < 64) {
            uint32_t r = (uint32_t)(rand01(b) * N);
            if (INSET(inK, r)) continue;
            inK[r >> 5] |= 1u << (r & 31);
            K[nk++] = r;
        }
        for (uint32_t p = 0; p < nk; p++) for (uint32_t q = p + 1; q < nk; q++)
            if (b->fx[K[p]] == b->fx[K[q]]) {
                uint32_t a = K[p] < K[q] ? K[p] : K[q], c = K[p] < K[q] ? K[q] : K[p];
                return set_var(b, v[0], a) ? -1 : set_var(b, v[1], c);
            }
        zero(set, sizeof set);
        uint32_t marked = 0;
        for (uint32_t z = 0; z < N; z++) {
            if (INSET(inK, z)) continue;
            for (uint32_t p = 0; p < nk; p++) if (b->fx[z] == b->fx[K[p]]) { set[z >> 5] |= 1u << (z & 31); marked++; break; }
        }
        int queries = 0;
        if (!marked || !bbht(b, at, set, lo, n, &x, &queries, 9 * (int)bq_sqrt((double)N) + 9)) continue;
        for (uint32_t p = 0; p < nk; p++)
            if (b->fx[K[p]] == b->fx[x]) {
                uint32_t a = K[p] < x ? K[p] : x, c = K[p] < x ? x : K[p];
                return set_var(b, v[0], a) ? -1 : set_var(b, v[1], c);
            }
    }
    return set_var(b, v[0], -1) ? -1 : set_var(b, v[1], -1);    /* not found within 20 tries: -1, -1 */
}

/* SIMON first TO last OF f INTO S: Simon's algorithm, QISA's QSIMON: the S with f(X) = f(X XOR S) for every X. Each
 * query is H, f as a phase (as PERIOD writes it), H and a measurement: a Y with Y . S = 0 mod 2; Gaussian
 * elimination over GF(2) on n - 1 independent Y gives S */
static int do_simon(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, n, v;
    if (alg_head(b, &i, &lo, &n, "SIMON", "") || of_table(b, at, &i, n, "SIMON 0 TO 3 OF ... INTO S") ||
        alg_into(b, &i, &v, 1, "SIMON") || sim_only(b, at, "SIMON")) return -1;
    b->pc = i;
    if (b->mode == M_REPLAY) return 0;
    if (n < 2) return fail(b, at, "SIMON takes at least 2 qubits", 0);
    uint32_t N = 1u << n, s0 = 0;
    for (uint32_t s = 1; s < N && !s0; s++) {
        uint32_t x = 0;
        while (x < N && b->fx[x] == b->fx[x ^ s]) x++;
        if (x == N) s0 = s;
    }
    if (!s0) return fail(b, at, "SIMON: the function has no S with f(X) = f(X XOR S) for every X", 0);
    const double g = 0.61803398874989484820;
    for (uint32_t k = 0; k < N; k++) { double t = b->fx[k] * g; t -= bq_floor(t); b->theta[k] = 2 * PI_ * t; }
    uint32_t rows[32] = {0};                                  /* rows[bit]: an equation with that leading bit */
    int rank = 0;
    for (int q = 0; q < 8 * n + 16 && rank < n - 1; q++) {
        for (int k = lo; k < lo + n; k++) sv_gate(b, BQ_H, k, 0, 0);
        diag_apply(b, at, b->theta, lo, n);
        for (int k = lo; k < lo + n; k++) sv_gate(b, BQ_H, k, 0, 0);
        uint32_t y = reg_measure(b, lo, n);
        reg_zero(b, lo, n, y);
        for (int bit = n - 1; bit >= 0 && y; bit--) {
            if (!(y >> bit & 1)) continue;
            if (!rows[bit]) { rows[bit] = y; rank++; y = 0; break; }
            y ^= rows[bit];
        }
    }
    /* S: a nonzero solution of the equations, checked on f */
    for (uint32_t s = 1; s < N; s++) {
        int ok = 1;
        for (int bit = 0; bit < n && ok; bit++) if (rows[bit] && (popc(rows[bit] & s) & 1)) ok = 0;
        if (!ok) continue;
        uint32_t x = 0;
        while (x < N && b->fx[x] == b->fx[x ^ s]) x++;
        if (x == N) return set_var(b, v, (double)s);
    }
    return set_var(b, v, -1);                                  /* too few equations: not found (no classical answer) */
}

/* SEARCH first TO last WHERE condition [INTO variable]: Grover's search, QISA's QSEARCH, over the numbers X that
 * qubits first..last hold. The qubits are put in equal superposition (H), then each round is the oracle (PHASE
 * WHERE condition) and the diffusion (H, PHASE WHERE X = 0, H); the number of rounds is chosen from how many X make
 * the condition true. INTO measures the qubits into the variable, as MEASURE first TO last INTO does. */
static int do_search(basiq *b)
{
    int at = b->pc, i = b->pc + 1, lo, hi;
    if (qubit_range(b, &i, &lo, &hi)) return -1;
    int n = hi - lo + 1;
    if (n > PHASE_MAX) return fail(b, at, "SEARCH takes up to 12 qubits", 0);
    uint32_t set[(1u << PHASE_MAX) / 32], zero_set[(1u << PHASE_MAX) / 32], N = 1u << n, marked = 0;
    if (where_set(b, at, &i, n, set, "SEARCH 0 TO 2 WHERE X = 5")) return -1;
    for (uint32_t k = 0; k < N; k++) marked += set[k >> 5] >> (k & 31) & 1;
    if (!marked) {
        char m[80];
        sbuf s = {m, 0, sizeof m};
        sb_str(&s, "SEARCH: no X from 0 to ");
        sb_int(&s, (int)N - 1);
        sb_str(&s, " makes the condition true");
        return fail(b, at, m, 0);
    }
    int into = -1;
    if (ISKW(i, K_INTO)) {
        into = ++i;
        if (!is_var_token(b, i)) return fail(b, i, "a variable is expected after INTO", 0);
        i++;
    }
    if (!ENDST(i)) return fail(b, i, "something is left after SEARCH", 0);
    if (recording(b) && b->cond) return fail(b, at, "on a device, SEARCH cannot depend on a measurement", 0);
    zero(zero_set, sizeof zero_set);
    zero_set[0] = 1;
    int rounds = grover_rounds(marked, N);
    for (int q = lo; q <= hi; q++) if (apply(b, at, BQ_H, q, 0, 0)) return -1;
    for (int r = 0; r < rounds; r++) {
        if (phase_apply(b, at, set, lo, n)) return -1;
        for (int q = lo; q <= hi; q++) if (apply(b, at, BQ_H, q, 0, 0)) return -1;
        if (phase_apply(b, at, zero_set, lo, n)) return -1;
        for (int q = lo; q <= hi; q++) if (apply(b, at, BQ_H, q, 0, 0)) return -1;
    }
    b->pc = i;
    if (into < 0) return 0;
    return measure_into(b, at, into, lo, n, set);              /* QSEARCH's check: f(N) true, else -1 */
}

/* CALL NAME [n [TIMES]]: runs the block's lines n times, then goes on after the CALL. On a device the block's
 * gates are written out each time. */
static int do_call(basiq *b)
{
    int at = b->pc, i = b->pc + 1, k = -1;
    if (TK(i).type == T_WORD && !TK(i).kw) {
        for (int j = 0; j < b->nblocks; j++)
            if (same_upper(b->src + TK(i).pos, TK(i).len, b->blocks[j].name)) { k = j; break; }
    }
    if (k < 0) return fail(b, i, "CALL needs the name of a BLOCK", 0);
    i++;
    double n = 1;
    if (!ENDST(i)) {
        int ni = i;
        b->taint = 0;
        if (expr(b, &i, &n)) return -1;
        if (b->taint && recording(b)) return fail(b, ni, "on a device, how often a block runs cannot come from a measurement", 0);
        if (ISKW(i, K_TIMES)) i++;
        if (n != (double)(long long)n || n < 0 || n > 10000) return fail(b, ni, "CALL NAME n TIMES: n from 0 to 10000", 0);
    }
    if (!ENDST(i)) return fail(b, i, "something is left after CALL", 0);
    if (recording(b) && b->cond) return fail(b, at, "on a device, CALL cannot depend on a measurement", 0);
    if (n == 0) { b->pc = i; return 0; }
    if (b->ncalls >= MAX_CALLS) return fail(b, at, "too many CALLs inside each other", 0);
    callent *c = &b->calls[b->ncalls++];
    c->ret = i; c->block = k; c->left = (int)n;
    b->pc = b->blocks[k].body;
    return 0;
}
/* END BLOCK: back to the CALL, or once more; reached without a CALL, the lines of a block are skipped */
static int do_end_block(basiq *b)
{
    if (!b->ncalls) { b->pc += 2; return 0; }
    callent *c = &b->calls[b->ncalls - 1];
    if (b->blocks[c->block].end != b->pc) return fail(b, b->pc, "this END BLOCK is not the end of the block that was called", 0);
    if (--c->left > 0) { b->pc = b->blocks[c->block].body; return 0; }
    b->pc = c->ret;
    b->ncalls--;
    return 0;
}
static int do_block(basiq *b)
{
    for (int k = 0; k < b->nblocks; k++)
        if (b->blocks[k].body == b->pc + 2) { b->pc = b->blocks[k].end + 2; return 0; }
    return fail(b, b->pc, "BLOCK without END BLOCK", 0);
}

static int do_qubits(basiq *b)
{
    int i = b->pc + 1, at = b->pc;
    double v;
    b->taint = 0;
    if (expr(b, &i, &v)) return -1;
    if (b->taint) return fail(b, at, "on a device, the number of qubits cannot come from a measurement", 0);
    if (!ENDST(i)) return fail(b, i, "QUBITS takes one number", 0);
    b->pc = i;
    int max = recording(b) || b->mode == M_REPLAY ? MAX_DEVICE_QUBITS : BASIQ_MAX_QUBITS;
    if (v != (double)(long long)v || v < 1 || v > max) {
        char m[60];
        sbuf s = {m, 0, sizeof m};
        sb_str(&s, recording(b) ? "a device here takes 1 to " : "the simulator takes 1 to ");
        sb_int(&s, max);
        sb_str(&s, " qubits");
        return fail(b, at, m, 0);
    }
    if (recording(b)) {
        if (b->ngates && (int)v != b->rq) return fail(b, at, "on a device, QUBITS comes once, before the gates", 0);
        b->rq = (int)v;
        return 0;
    }
    if (b->mode == M_REPLAY) { b->rq = (int)v; return 0; }
    sv_reset(b, (int)v);
    return 0;
}

static int do_measure(basiq *b)
{
    int i = b->pc + 1, at = b->pc, q, last;
    if (qubit_range(b, &i, &q, &last)) return -1;
    if (!ISKW(i, K_INTO)) return fail(b, i, "MEASURE q INTO variable", 0);
    i++;
    if (!is_var_token(b, i)) return fail(b, i, "a variable is expected after INTO", 0);
    var *v = var_of(b, i);
    if (!v) return fail(b, i, "too many variables", 0);
    i++;
    if (!ENDST(i)) return fail(b, i, "something is left after MEASURE", 0);
    b->pc = i;
    int n = last - q + 1;
    if (recording(b)) {
        if (b->cond) return fail(b, at, "on a device, MEASURE cannot depend on a measurement", 0);
        if (b->nclbits + n > MAX_CLBITS) return fail(b, at, "a device takes up to 64 measurements", 0);
        for (int k = 0; k < n; k++) {
            int c = b->nclbits++;
            sbuf s = {b->clname[c], 0, 16};
            int nl = slen(v->name);
            if (n == 1) sb_str(&s, v->name);
            else { sb_add(&s, v->name, nl > 12 ? 12 : nl); sb_str(&s, "."); sb_int(&s, k); }
            b->clname[c][s.n < 16 ? s.n : 15] = 0;
            if (add_gate(b, at, BQ_MEASURE, q + k, c, 0)) return -1;
        }
        v->measured = 1; v->clbit = n == 1 ? (int8_t)(b->nclbits - 1) : -1; v->v = 0;
        return 0;
    }
    double r = 0;
    for (int k = 0; k < n; k++) {
        int bit = b->mode == M_REPLAY ? (int)(b->reg >> b->mcount++ & 1) : sv_measure(b, q + k);
        r += (double)bit * (double)(1u << k);
    }
    v->v = r;
    return 0;
}

static int do_reset(basiq *b)
{
    int i = b->pc + 1, at = b->pc, q, last;
    if (qubit_range(b, &i, &q, &last)) return -1;
    if (!ENDST(i)) return fail(b, i, "RESET takes one qubit, or a range: RESET 0 TO 2", 0);
    b->pc = i;
    for (int k = q; k <= last; k++) {
        if (recording(b)) { if (add_gate(b, at, BQ_RESET, k, 0, 0)) return -1; continue; }
        if (b->mode == M_REPLAY) continue;
        if (sv_measure(b, k)) sv_gate(b, BQ_X, k, 0, 0);
    }
    return 0;
}

static int do_show(basiq *b)
{
    int i = b->pc + 1, q = -1;
    if (!ENDST(i) && qubit_arg(b, &i, &q)) return -1;
    if (!ENDST(i)) return fail(b, i, "SHOW takes one qubit, or none for all", 0);
    b->pc = i;
    if (b->mode != M_NORMAL && !(b->mode == M_BATCH && b->shot == 0)) return 0;   /* in RUN: the first shot only */
    if (!b->nq) return fail(b, b->pc, "QUBITS n is needed before SHOW", 0);
    char t[160];
    sbuf s = {t, 0, sizeof t};
    uint32_t dim = 1u << b->nq;
    b->show_q = q;
    for (uint32_t k = 0; k < dim; k++) b->probs[k] = b->re[k] * b->re[k] + b->im[k] * b->im[k];
    if (q >= 0) {
        double p0 = 0, xr = 0, xi = 0;
        for (uint32_t k = 0; k < dim; k++) {
            if (k >> q & 1) continue;
            uint32_t j = k | 1u << q;
            p0 += b->probs[k];
            xr += b->re[k] * b->re[j] + b->im[k] * b->im[j];   /* a0 * conjunction(a1) */
            xi += b->im[k] * b->re[j] - b->re[k] * b->im[j];
        }
        b->bloch[0] = 2 * xr; b->bloch[1] = -2 * xi; b->bloch[2] = 2 * p0 - 1;
        sb_str(&s, "qubit "); sb_int(&s, q); sb_str(&s, ": P(1) = ");
        double p1 = 1 - p0;
        sb_num(&s, bq_floor(p1 * 1000 + 0.5) / 1000);
        sb_str(&s, "  Bloch x = "); sb_num(&s, bq_floor(b->bloch[0] * 100 + 0.5) / 100);
        sb_str(&s, " y = "); sb_num(&s, bq_floor(b->bloch[1] * 100 + 0.5) / 100);
        sb_str(&s, " z = "); sb_num(&s, bq_floor(b->bloch[2] * 100 + 0.5) / 100);
        sb_str(&s, "\n");
        if (b->col) say(b, "\n");
        say(b, t);
    } else {
        if (b->col) say(b, "\n");
        for (uint32_t k = 0; k < dim; k++) {
            if (b->probs[k] < 0.0005) continue;
            s.n = 0;
            for (int bit = b->nq - 1; bit >= 0; bit--) sb_str(&s, (k >> bit & 1) ? "1" : "0");
            sb_str(&s, " ");
            int bar = (int)(b->probs[k] * 20 + 0.5);
            for (int c = 0; c < 20; c++) sb_str(&s, c < bar ? "#" : ".");
            sb_str(&s, " ");
            sb_num(&s, bq_floor(b->probs[k] * 1000 + 0.5) / 10);
            sb_str(&s, "%\n");
            say(b, t);
        }
    }
    b->col = 0;
    return BASIQ_SHOW;
}

static int do_print(basiq *b)
{
    int i = b->pc + 1, newline = 1;
    while (!ENDST(i)) {
        newline = 1;
        if (TK(i).type == T_STR) {
            out(b, b->src + TK(i).pos, TK(i).len);
            i++;
        } else {
            double v;
            b->taint = 0;
            if (expr(b, &i, &v)) return -1;
            char t[40];
            sbuf s = {t, 0, sizeof t};
            sb_num(&s, v);
            out(b, t, s.n);
        }
        if (ISOP(i, ';')) { i++; newline = 0; }
        else if (ISOP(i, ',')) {
            i++; newline = 0;
            int pad = 10 - b->col % 10;
            while (pad--) out(b, " ", 1);
        } else if (!ENDST(i)) return fail(b, i, "PRINT: put ; or , between the parts", 0);
    }
    if (newline) out(b, "\n", 1);
    b->pc = i;
    return 0;
}

static int do_assign(basiq *b, int i)
{
    if (!is_var_token(b, i)) return fail(b, i, "a variable is expected", 0);
    var *v = var_of(b, i);
    if (!v) return fail(b, i, "too many variables", 0);
    i++;
    if (!ISOP(i, '=')) return fail(b, i, "\"=\" is expected", 0);
    i++;
    double x;
    b->taint = 0;
    if (expr(b, &i, &x)) return -1;
    if (!ENDST(i)) return fail(b, i, "something is left after the value", 0);
    v->v = x;
    if (recording(b)) { v->measured = (int8_t)b->taint; v->clbit = -1; }
    b->pc = i;
    return 0;
}

static int do_input(basiq *b)
{
    int i = b->pc + 1, at = b->pc;
    char prompt[200];
    sbuf s = {prompt, 0, sizeof prompt};
    if (TK(i).type == T_STR) {
        sb_add(&s, b->src + TK(i).pos, TK(i).len);
        i++;
        if (ISOP(i, ';') || ISOP(i, ',')) i++;
    }
    if (!is_var_token(b, i)) return fail(b, i, "INPUT needs a variable", 0);
    var *v = var_of(b, i);
    if (!v) return fail(b, i, "too many variables", 0);
    i++;
    if (!ENDST(i)) return fail(b, i, "INPUT takes one variable", 0);
    b->pc = i;
    if (b->mode == M_COMPILE) return fail(b, at, "INPUT is asked while the program runs; the compiler needs the value in the program (LET)", 0);
    int nth = b->input_nth++;
    b->pending_input = -1;
    if (b->mode != M_NORMAL) {                  /* in RUN each INPUT is asked in the first shot only */
        for (int k = 0; k < b->ninputs; k++)
            if (b->inputs[k].pc == at && b->inputs[k].nth == nth) {
                v->v = b->inputs[k].v;
                if (recording(b)) { v->measured = 0; v->clbit = -1; }
                return 0;
            }
        if (b->mode == M_REPLAY) { v->v = 0; return 0; }
        if (b->ninputs < MAX_INPUTS) {
            b->inputs[b->ninputs].pc = at; b->inputs[b->ninputs].nth = nth; b->inputs[b->ninputs].v = 0;
            b->pending_input = b->ninputs++;
        }
    }
    if (b->col) say(b, "\n");
    sb_str(&s, "? ");
    say(b, prompt);
    b->col = 0;
    b->pending_var = (int)(v - b->vars);
    if (recording(b)) { v->measured = 0; v->clbit = -1; }
    b->wait = W_INPUT;
    return BASIQ_INPUT;
}

void basiq_input(basiq *b, double value)
{
    if (b->wait != W_INPUT) return;
    b->vars[b->pending_var].v = value;
    if (b->pending_input >= 0) b->inputs[b->pending_input].v = value;
    b->wait = W_DONE;
}

static int find_line(basiq *b, int at, double target, int *pc)
{
    for (int k = 0; k < b->nlines; k++)
        if (b->lines[k].num >= 0 && b->lines[k].num == target) { *pc = b->lines[k].tok; return 0; }
    char m[40];
    sbuf s = {m, 0, sizeof m};
    sb_str(&s, "there is no line ");
    sb_num(&s, target);
    return fail(b, at, m, 0);
}

static int do_goto(basiq *b)
{
    int i = b->pc + 1, at = b->pc;
    double v;
    b->taint = 0;
    if (expr(b, &i, &v)) return -1;
    if (b->taint && recording(b)) return fail(b, at, "on a device, GOTO cannot depend on a measurement", 0);
    if (!ENDST(i)) return fail(b, i, "GOTO takes a line number", 0);
    return find_line(b, at, v, &b->pc);
}

static int do_for(basiq *b)
{
    int i = b->pc + 1, at = b->pc;
    if (!is_var_token(b, i)) return fail(b, i, "FOR needs a variable: FOR I = 1 TO 10", 0);
    var *v = var_of(b, i);
    if (!v) return fail(b, i, "too many variables", 0);
    i++;
    if (!ISOP(i, '=')) return fail(b, i, "FOR I = 1 TO 10", 0);
    i++;
    double from, to, step = 1;
    b->taint = 0;
    if (expr(b, &i, &from)) return -1;
    if (!ISKW(i, K_TO)) return fail(b, i, "TO is missing in FOR", 0);
    i++;
    if (expr(b, &i, &to)) return -1;
    if (ISKW(i, K_STEP)) { i++; if (expr(b, &i, &step)) return -1; }
    if (b->taint && recording(b)) return fail(b, at, "on a device, a loop cannot depend on a measurement", 0);
    if (step == 0) return fail(b, at, "STEP 0 never ends", 0);
    if (!ENDST(i)) return fail(b, i, "something is left after FOR", 0);
    v->v = from;
    if (recording(b)) { v->measured = 0; v->clbit = -1; }
    if ((step > 0 && from > to) || (step < 0 && from < to)) {         /* no turn at all: after the NEXT */
        int depth = 0;
        for (int k = i; TK(k).type != T_END; k++) {
            if (ISKW(k, K_FOR) && is_statement_start(b, k)) depth++;
            if (ISKW(k, K_NEXT) && is_statement_start(b, k)) {
                if (!depth) {
                    k++;
                    if (is_var_token(b, k)) k++;
                    b->pc = k;
                    return 0;
                }
                depth--;
            }
        }
        return fail(b, at, "FOR without NEXT", 0);
    }
    int k = b->nfor;
    for (int j = 0; j < b->nfor; j++) if (b->fors[j].var == (int)(v - b->vars)) { k = j; break; }
    if (k == MAX_FOR) return fail(b, at, "too many loops inside each other", 0);
    b->nfor = k + 1;
    b->fors[k].var = (int)(v - b->vars);
    b->fors[k].limit = to; b->fors[k].step = step; b->fors[k].body = i;
    b->pc = i;
    return 0;
}

static int do_next(basiq *b)
{
    int i = b->pc + 1, at = b->pc;
    int k = b->nfor - 1;
    if (is_var_token(b, i)) {
        var *v = var_of(b, i);
        i++;
        while (k >= 0 && b->fors[k].var != (int)(v - b->vars)) k--;
    }
    if (k < 0) return fail(b, at, "NEXT without FOR", 0);
    if (!ENDST(i)) return fail(b, i, "something is left after NEXT", 0);
    forent *f = &b->fors[k];
    var *v = &b->vars[f->var];
    v->v += f->step;
    if ((f->step > 0 && v->v <= f->limit) || (f->step < 0 && v->v >= f->limit)) { b->nfor = k + 1; b->pc = f->body; }
    else { b->nfor = k; b->pc = i; }
    return 0;
}

/* the end of IF's THEN part (its ELSE or the end of the line) and of the ELSE part */
static void if_parts(basiq *b, int then, int *els, int *eol)
{
    int depth = 0, i = then;
    *els = -1;
    for (; TK(i).type != T_EOL && TK(i).type != T_END; i++) {
        if (ISKW(i, K_IF)) depth++;
        if (ISKW(i, K_ELSE)) {
            if (!depth && *els < 0) *els = i;
            else if (depth) depth--;
        }
    }
    *eol = i;
}

/* record: a condition on measured variables as QARM_IF, when it is A = 1, A <> 0, A = 1 AND B = 0 on bits
 * measured one after the other; 0 when it is not that */
static uint32_t qisa_condition(basiq *b, int i, int end)
{
    int lo = 99, hi = -1, n = 0;
    uint32_t val = 0;
    int bits[8];
    int vals[8];
    while (i < end) {
        if (n == 8) return 0;
        int vi = i, ni = i + 2;
        if (TK(i).type == T_NUM && is_var_token(b, i + 2)) { vi = i + 2; ni = i; }
        if (!is_var_token(b, vi) || TK(ni).type != T_NUM) return 0;
        int op = (int)TK(i + 1).num;
        if (TK(i + 1).type != T_OP || (op != '=' && op != OP_NE)) return 0;
        var *v = var_of(b, vi);
        if (!v || v->clbit < 0) return 0;
        double c = TK(ni).num;
        if (c != 0 && c != 1) return 0;
        int bit = op == '=' ? (int)c : 1 - (int)c;
        for (int k = 0; k < n; k++) if (bits[k] == v->clbit) return 0;
        bits[n] = v->clbit; vals[n] = bit; n++;
        if (v->clbit < lo) lo = v->clbit;
        if (v->clbit > hi) hi = v->clbit;
        i += 3;
        if (i < end) { if (!ISKW(i, K_AND)) return 0; i++; }
    }
    if (!n || hi - lo + 1 != n) return 0;
    for (int k = 0; k < n; k++) val |= (uint32_t)vals[k] << (bits[k] - lo);
    return 0x80000000u | (uint32_t)(n - 1) << 24 | (val & 0xffu) << 8 | (uint32_t)lo;
}

/* record: is the statement range [i, end) only gates (1), only calculations and PRINT (2), or mixed (0)? */
static int branch_kind(basiq *b, int i, int end)
{
    int gates = 0, other = 0;
    for (int k = i; k < end; k++) {
        if (!(k == i || ISOP(k - 1, ':'))) continue;
        int kw = TK(k).kw;
        if (TK(k).type == T_NUM) return 0;                          /* THEN 100: a jump */
        if (TK(k).type == T_WORD && gate_kind(kw) && !ISOP(k + 1, '=')) gates++;
        else if (kw == K_RESET || kw == K_PHASE || kw == K_SEARCH || kw == K_PERIOD || kw == K_BV || kw == K_MIN || kw == K_QCOUNT || kw == K_AMPEST ||
                 kw == K_COLLISION || kw == K_SIMON) gates++;
        else if (kw == K_PRINT || kw == K_LET || kw == K_SHOW || (is_var_token(b, k) && ISOP(k + 1, '='))) other++;
        else return 0;
    }
    if (gates && other) return 0;
    return gates ? 1 : 2;
}
/* record: the variables a skipped branch sets become measured */
static void taint_assigned(basiq *b, int i, int end)
{
    for (int k = i; k < end; k++) {
        if (!(k == i || ISOP(k - 1, ':'))) continue;
        int j = ISKW(k, K_LET) ? k + 1 : k;
        if (is_var_token(b, j) && ISOP(j + 1, '=')) { var *v = var_of(b, j); if (v) { v->measured = 1; v->clbit = -1; } }
    }
}

static int exec_range(basiq *b, int from, int end, uint32_t cond);

static int do_if(basiq *b)
{
    int i = b->pc + 1, at = b->pc, cstart = i;
    double v;
    b->taint = 0;
    if (expr(b, &i, &v)) return -1;
    int measured = b->taint, cend = i;
    if (!ISKW(i, K_THEN)) {
        if (ISKW(i, K_GOTO)) { /* IF ... GOTO 100 */ }
        else return fail(b, i, "THEN is missing after IF", 0);
    }
    int then = i + 1, els, eol;
    if_parts(b, then, &els, &eol);
    if (recording(b) && measured) {
        int tend = els >= 0 ? els : eol;
        int k1 = branch_kind(b, then, tend), k2 = els >= 0 ? branch_kind(b, els + 1, eol) : 2;
        if (k1 == 2 && k2 == 2) {                                   /* only printing: the replay does it */
            taint_assigned(b, then, tend);
            if (els >= 0) taint_assigned(b, els + 1, eol);
            b->pc = eol;
            return 0;
        }
        if (!k1 || !k2 || (k1 == 1 && k2 == 2 && els >= 0) || (k1 == 2 && k2 == 1))
            return fail(b, at, "on a device, IF on a measurement may choose gates or printing, not both, and not jump", 0);
        uint32_t c = qisa_condition(b, cstart, cend);
        if (!c) return fail(b, at, "on a device, a gate can depend on measurements only as IF A = 1 THEN (or A = 1 AND B = 0, measured one after the other)", 0);
        if (b->cond) return fail(b, at, "on a device, IF on a measurement cannot stand inside another", 0);
        if (exec_range(b, then, tend, c)) return -1;
        if (els >= 0) {
            if ((c >> 24 & 0x7f) != 0) return fail(b, at, "on a device, ELSE with gates needs a condition on one measurement", 0);
            if (exec_range(b, els + 1, eol, c ^ 0x100u)) return -1;
        }
        b->pc = eol;
        return 0;
    }
    if (ISKW(i, K_GOTO)) {                                          /* IF cond GOTO n */
        if (v != 0) { b->pc = i; return 0; }
        b->pc = eol;
        return 0;
    }
    if (v != 0) {
        if (TK(then).type == T_NUM && ENDST(then + 1)) return find_line(b, at, TK(then).num, &b->pc);
        b->pc = then;
    } else if (els >= 0) {
        if (TK(els + 1).type == T_NUM && ENDST(els + 2)) return find_line(b, at, TK(els + 1).num, &b->pc);
        b->pc = els + 1;
    } else b->pc = eol;
    return 0;
}

static int exec_stmt(basiq *b);

/* record: the gates of an IF's part, each with condition cond */
static int exec_range(basiq *b, int from, int end, uint32_t cond)
{
    b->cond = cond;
    b->pc = from;
    while (b->pc < end) {
        if (ISOP(b->pc, ':')) { b->pc++; continue; }
        int rc = exec_stmt(b);
        if (rc) { b->cond = 0; return rc < 0 ? rc : 0; }
    }
    b->cond = 0;
    return 0;
}

/* one statement at b->pc: 0 on, or an event, or BASIQ_ERROR */
static int exec_stmt(basiq *b)
{
    int i = b->pc;
    const tok *t = &TK(i);
    if (t->type == T_NUM) return fail(b, i, "a statement is expected here", 0);
    if (t->type != T_WORD) return fail(b, i, "a statement is expected here", 0);
    if (is_var_token(b, i) && ISOP(i + 1, '=')) return do_assign(b, i);
    switch (t->kw) {
    case K_LET: return do_assign(b, i + 1);
    case K_QUBITS: return do_qubits(b);
    case K_H: case K_X: case K_Y: case K_Z: case K_S: case K_T: case K_RX: case K_RY: case K_RZ: case K_CNOT:
    case K_CX: case K_CZ: case K_SWAP: return do_gate(b, t->kw);
    case K_MEASURE: return do_measure(b);
    case K_RESET: return do_reset(b);
    case K_PHASE: return do_phase(b);
    case K_SEARCH: return do_search(b);
    case K_PERIOD: return do_period(b);
    case K_BV: return do_bv(b);
    case K_MIN: return do_min(b);
    case K_QCOUNT: return do_count(b);
    case K_AMPEST: return do_ampest(b);
    case K_COLLISION: return do_collision(b);
    case K_SIMON: return do_simon(b);
    case K_CALL: return do_call(b);
    case K_BLOCK: return do_block(b);
    case K_SHOW: return do_show(b);
    case K_PRINT: return do_print(b);
    case K_INPUT: return do_input(b);
    case K_IF: return do_if(b);
    case K_FOR: return do_for(b);
    case K_NEXT: return do_next(b);
    case K_GOTO: return do_goto(b);
    case K_CONFIG:                                              /* read at loading */
        while (!(TK(b->pc).type == T_EOL || TK(b->pc).type == T_END || ISOP(b->pc, ':'))) b->pc++;
        return 0;
    case K_END: if (ISKW(i + 1, K_BLOCK)) return do_end_block(b); b->pc = b->ntok; return 0;
    case K_RUN: return 0;                                       /* handled by the loop */
    case K_ELSE: return fail(b, i, "ELSE without IF", 0);
    default: break;
    }
    if (!t->kw) {
        char w[20];
        int n = t->len < 19 ? t->len : 19;
        copy(w, b->src + t->pos, (uint32_t)n);
        w[n] = 0;
        return fail(b, i, "unknown statement: ", w);
    }
    return fail(b, i, KW[t->kw], " cannot start a statement");
}

/* ---------- running ---------- */

static void reset_shot(basiq *b)
{
    for (int k = 0; k < b->nvars; k++) { b->vars[k].v = 0; b->vars[k].measured = 0; b->vars[k].clbit = -1; }
    b->nfor = 0;
    b->ncalls = 0;
    b->pc = 0;
    b->nq = 0;
    b->mcount = 0;
    b->cond = 0;
    b->shotlen = 0;
    b->input_nth = 0;
    b->col = 0;
}

static int device_mode(const basiq *b) { return streq_ci(basiq_config(b, "QPU"), "IBM"); }

static void start(basiq *b)
{
    b->started = 1;
    b->nvars = 0;
    b->ninputs = 0;
    b->nkinds = 0; b->poolen = 0; b->other = 0;
    b->ngates = b->rq = b->nclbits = 0;
    b->batch_seed = next_rand(b);
    reset_shot(b);
    b->shot = 0;
    b->device = 0;
    if (b->run_tok < 0) {
        b->mode = M_NORMAL;
        if (device_mode(b))
            say(b, "(CONFIG QPU=IBM: the device runs the lines before RUN n TIMES; this program has no RUN, so it runs on the simulator)\n");
    } else if (device_mode(b)) { b->mode = M_RECORD; b->device = 1; b->rng = b->batch_seed; }
    else b->mode = M_BATCH;
}

/* a shot ended (RUN reached, END, or the last line) */
static int shot_done(basiq *b)
{
    if (b->mode == M_BATCH) {
        count_shot(b);
        if (++b->shot < b->shots) { reset_shot(b); return 0; }
        print_table(b, "the simulator");
        b->mode = M_NORMAL;
        b->pc = b->run_tok;
        while (TK(b->pc).type != T_EOL && TK(b->pc).type != T_END) b->pc++;
        return 0;
    }
    if (b->mode == M_RECORD) {
        if (!b->nclbits) return fail(b, b->run_tok, "nothing is measured before RUN: MEASURE q INTO A", 0);
        b->wait = W_DEVICE;
        return BASIQ_DEVICE;
    }
    return 0;
}

int basiq_run(basiq *b)
{
    if (b->wait == W_ERROR) return BASIQ_ERROR;
    if (b->wait == W_INPUT) return BASIQ_INPUT;
    if (b->wait == W_DEVICE) return BASIQ_DEVICE;
    if (!b->ntok && !b->nlines) return BASIQ_DONE;
    if (!b->started) start(b);
    for (int budget = STEP_BUDGET; budget > 0; budget--) {
        const tok *t = &TK(b->pc);
        if (t->type == T_EOL) { b->pc++; continue; }
        if (ISOP(b->pc, ':')) { b->pc++; continue; }
        if (ISKW(b->pc, K_ELSE)) {                                  /* the THEN part ran: skip the ELSE part */
            while (TK(b->pc).type != T_EOL && TK(b->pc).type != T_END) b->pc++;
            continue;
        }
        int at_run = b->pc == b->run_tok && b->mode != M_NORMAL;
        if (t->type == T_END || at_run || (b->pc >= b->ntok)) {
            if (b->mode == M_NORMAL) {
                if (b->col) out_s(b, "\n");
                b->wait = W_DONE; b->started = 0;
                return BASIQ_DONE;
            }
            int rc = shot_done(b);
            if (rc) return rc;
            continue;
        }
        if (b->pc == b->run_tok) {                                  /* after the RUN: on */
            while (TK(b->pc).type != T_EOL && TK(b->pc).type != T_END) b->pc++;
            continue;
        }
        int rc = exec_stmt(b);
        if (rc == BASIQ_ERROR) return rc;
        if (rc == BASIQ_SHOW || rc == BASIQ_INPUT) return rc;
    }
    return BASIQ_BUSY;
}

/* ---------- a device's results ---------- */

const basiq_gate *basiq_circuit(const basiq *b, int *gates, int *qubits, int *clbits)
{
    if (gates) *gates = b->ngates;
    if (qubits) *qubits = b->rq;
    if (clbits) *clbits = b->nclbits;
    return b->gates;
}
int basiq_shots(const basiq *b) { return b->shots; }
const char *basiq_clbit_name(const basiq *b, int k) { return k >= 0 && k < b->nclbits ? b->clname[k] : ""; }
int basiq_show_qubit(const basiq *b) { return b->show_q; }
const double *basiq_show_bloch(const basiq *b) { return b->bloch; }
int basiq_show_qubits(const basiq *b) { return b->nq; }
const double *basiq_show_probs(const basiq *b) { return b->probs; }

void basiq_results(basiq *b, const uint64_t *registers, int shots, const char *label)
{
    if (b->wait != W_DEVICE) return;
    b->mode = M_REPLAY;
    b->wait = W_DONE;
    b->shots = shots;
    for (int s = 0; s < shots; s++) {
        reset_shot(b);
        b->rng = b->batch_seed;
        b->reg = registers[s];
        int guard = STEP_BUDGET * 5;
        while (guard-- > 0) {
            const tok *t = &TK(b->pc);
            if (t->type == T_EOL || ISOP(b->pc, ':')) { b->pc++; continue; }
            if (ISKW(b->pc, K_ELSE)) { while (TK(b->pc).type != T_EOL && TK(b->pc).type != T_END) b->pc++; continue; }
            if (t->type == T_END || b->pc == b->run_tok || b->pc >= b->ntok) break;
            int rc = exec_stmt(b);
            if (rc == BASIQ_ERROR) return;
            if (rc == BASIQ_INPUT) { fail(b, b->pc, "INPUT came up again on the device's replay", 0); return; }
        }
        count_shot(b);
    }
    print_table(b, label && *label ? label : "the device");
    /* on after RUN, once, on the simulator */
    b->nfor = 0;
    b->mode = M_NORMAL;
    b->pc = b->run_tok;
    while (TK(b->pc).type != T_EOL && TK(b->pc).type != T_END) b->pc++;
}

void basiq_fail(basiq *b, const char *message)
{
    sbuf s = {b->err, 0, sizeof b->err};
    sb_str(&s, message && *message ? message : "the device failed");
    b->wait = W_ERROR;
}

int basiq_compile(basiq *b)
{
    if (b->wait == W_ERROR) return BASIQ_ERROR;
    b->started = 1;
    b->nvars = 0; b->ninputs = 0;
    b->ngates = b->rq = b->nclbits = 0;
    b->batch_seed = next_rand(b);
    b->rng = b->batch_seed;
    reset_shot(b);
    b->mode = M_COMPILE;
    for (int budget = STEP_BUDGET * 5; budget > 0; budget--) {
        const tok *t = &TK(b->pc);
        if (t->type == T_EOL || ISOP(b->pc, ':')) { b->pc++; continue; }
        if (ISKW(b->pc, K_ELSE)) { while (TK(b->pc).type != T_EOL && TK(b->pc).type != T_END) b->pc++; continue; }
        if (t->type == T_END || b->pc == b->run_tok || b->pc >= b->ntok) {
            if (!b->nclbits) return fail(b, b->pc, "nothing is measured: MEASURE q INTO A", 0);
            if (!b->rq) return fail(b, b->pc, "QUBITS n is missing", 0);
            return 0;
        }
        if (exec_stmt(b) == BASIQ_ERROR) return BASIQ_ERROR;
    }
    return fail(b, b->pc, "the program does not end (a loop without end?)", 0);
}
