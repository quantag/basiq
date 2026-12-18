/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Quantag IT Solutions GmbH
 *
 * basiq_ibm.c: a BASIQ program's circuit on IBM Quantum, over IBM's REST API with libcurl.
 *
 *   1. POST {iam}/identity/token             the API key becomes a bearer token
 *   2. GET  {api}/backends/{dev}/configuration and /properties
 *   3. qarm_rt_ibm_djob() of libqarm          the job: the dynamic circuit compiled for the device (its ISA, layout
 *                                             and routing) as OpenQASM 3, in a Sampler V2 request
 *   4. POST {api}/jobs, then GET {api}/jobs/{id} until it is Completed
 *   5. GET  {api}/jobs/{id}/results           results[0].data.c.samples: one hex number per shot, bit k = clbit k
 *
 * Only step 3 is libqarm's (a free binary of the QNative release); everything else is here. {api} is
 * https://quantum.cloud.ibm.com/api/v1, or https://REGION.quantum.cloud.ibm.com/api/v1 for the region named in the
 * CRN; URL= and IAM_URL= in CONFIG replace them (for a stand-in of IBM's API in tests). */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <curl/curl.h>
#include "basiq_ibm.h"

#define API_VERSION "2026-04-15"

/* libqarm (include/qarm_rt.h): the IBM job of a dynamic circuit, a JSON text to free(), or NULL */
typedef struct { uint32_t qubits, gates, clbits, flags; const void *g; } ibm_dcircuit;
extern char *qarm_rt_ibm_djob(const ibm_dcircuit *c, int shots, const char *device, const char *configuration,
                              const char *properties, int *twoq);
extern const char *qarm_lib_last_message(void);

typedef struct { char *s; size_t n, cap; } buf;

static size_t take(char *p, size_t size, size_t n, void *user)
{
    buf *b = user;
    size_t k = size * n;
    if (b->n + k + 1 > b->cap) {
        size_t cap = (b->n + k + 1) * 2;
        char *s = realloc(b->s, cap);
        if (!s) return 0;
        b->s = s;
        b->cap = cap;
    }
    memcpy(b->s + b->n, p, k);
    b->n += k;
    b->s[b->n] = 0;
    return k;
}

/* one request: the status (0 when there was no answer), the body in out (free it) */
static long http(const char *method, const char *url, struct curl_slist *h, const char *body, buf *out, char *why, size_t wlen)
{
    CURL *c = curl_easy_init();
    if (!c) { snprintf(why, wlen, "libcurl did not start"); return 0; }
    out->s = NULL; out->n = out->cap = 0;
    take("", 1, 0, out);
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, method);
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, take);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, out);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    if (body) curl_easy_setopt(c, CURLOPT_POSTFIELDS, body);
    CURLcode rc = curl_easy_perform(c);
    long status = 0;
    if (rc == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    else snprintf(why, wlen, "could not reach %s (%s)", url, curl_easy_strerror(rc));
    curl_easy_cleanup(c);
    return status;
}

/* the text value of "key" in a JSON text, after the position from (enough for IBM's answers) */
static int json_text(const char *j, const char *key, char *out, size_t n)
{
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = j ? strstr(j, pat) : NULL;
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == ':') p++;
    if (*p != '"') return 0;
    p++;
    size_t k = 0;
    for (; *p && *p != '"' && k + 1 < n; p++) {
        if (*p == '\\' && p[1]) p++;
        out[k++] = *p;
    }
    out[k] = 0;
    return 1;
}

/* IBM's message in an error answer, or its first characters */
static void reason(const buf *b, long status, const char *what, char *why, size_t wlen)
{
    char m[300];
    if (!json_text(b->s, "message", m, sizeof m) && !json_text(b->s, "errorMessage", m, sizeof m)) {
        snprintf(m, sizeof m, "%.200s", b->s ? b->s : "");
    }
    snprintf(why, wlen, "%s: IBM answered %ld: %s", what, status, m);
}

static void sleep_s(double s)
{
    struct timespec t = {(time_t)s, (long)((s - (double)(time_t)s) * 1e9)};
    nanosleep(&t, NULL);
}

int basiq_ibm_run(const basiq_ibm *o, const basiq_gate *gates, int ngates, int qubits, int clbits, int shots,
                  uint64_t *regs, char *job, size_t jlen, char *why, size_t wlen)
{
    int ok = 0;
    char api[300], iam[300], tok[4096], url[600], auth[4200], crn[400], dev[64];
    char *jobtext = NULL;
    buf conf = {0}, props = {0}, r = {0};
    struct curl_slist *h = NULL;
    job[0] = 0;
    snprintf(dev, sizeof dev, "%s", o->device && *o->device ? o->device : "ibm_fez");
    snprintf(crn, sizeof crn, "%s", o->crn);
    if (o->url && *o->url) snprintf(api, sizeof api, "%s", o->url);
    else {
        char region[64] = "us-east";
        const char *p = o->crn;
        for (int f = 0; f < 5 && p; f++) { p = strchr(p, ':'); if (p) p++; }
        if (p) { size_t n = strcspn(p, ":"); if (n && n < sizeof region) { memcpy(region, p, n); region[n] = 0; } }
        if (!strcmp(region, "us-east")) snprintf(api, sizeof api, "https://quantum.cloud.ibm.com/api/v1");
        else snprintf(api, sizeof api, "https://%s.quantum.cloud.ibm.com/api/v1", region);
    }
    snprintf(iam, sizeof iam, "%s", o->iam_url && *o->iam_url ? o->iam_url : "https://iam.cloud.ibm.com");
    curl_global_init(CURL_GLOBAL_DEFAULT);

    /* 1. the token */
    {
        CURL *c = curl_easy_init();
        char *k = curl_easy_escape(c, o->key, 0);
        size_t blen = strlen(k) + 100;
        char *body = malloc(blen);
        snprintf(body, blen, "grant_type=urn%%3Aibm%%3Aparams%%3Aoauth%%3Agrant-type%%3Aapikey&apikey=%s", k);
        curl_free(k);
        curl_easy_cleanup(c);
        struct curl_slist *f = curl_slist_append(NULL, "Content-Type: application/x-www-form-urlencoded");
        f = curl_slist_append(f, "Accept: application/json");
        snprintf(url, sizeof url, "%s/identity/token", iam);
        long st = http("POST", url, f, body, &r, why, wlen);
        free(body);
        curl_slist_free_all(f);
        if (!st) goto done;
        if (st != 200 || !json_text(r.s, "access_token", tok, sizeof tok)) { reason(&r, st, "IBM Cloud refused the KEY", why, wlen); goto done; }
        free(r.s); r.s = NULL;
    }
    snprintf(auth, sizeof auth, "Authorization: Bearer %s", tok);
    h = curl_slist_append(h, auth);
    snprintf(url, sizeof url, "Service-CRN: %s", crn);
    h = curl_slist_append(h, url);
    h = curl_slist_append(h, "IBM-API-Version: " API_VERSION);
    h = curl_slist_append(h, "Accept: application/json");
    h = curl_slist_append(h, "Content-Type: application/json");

    /* 2. the device */
    snprintf(url, sizeof url, "%s/backends/%s/configuration", api, dev);
    long st = http("GET", url, h, NULL, &conf, why, wlen);
    if (!st) goto done;
    if (st != 200) { reason(&conf, st, dev, why, wlen); goto done; }
    snprintf(url, sizeof url, "%s/backends/%s/properties", api, dev);
    st = http("GET", url, h, NULL, &props, why, wlen);
    if (!st) goto done;
    if (st != 200) { reason(&props, st, dev, why, wlen); goto done; }

    /* 3. the job, compiled for the device by libqarm */
    {
        ibm_dcircuit c = {(uint32_t)qubits, (uint32_t)ngates, (uint32_t)clbits, 0, gates};
        int twoq = 0;
        jobtext = qarm_rt_ibm_djob(&c, shots, dev, conf.s, props.s, &twoq);
        if (!jobtext) { snprintf(why, wlen, "libqarm could not compile the circuit for %s: %s", dev, qarm_lib_last_message()); goto done; }
    }

    /* 4. send it and wait */
    snprintf(url, sizeof url, "%s/jobs", api);
    st = http("POST", url, h, jobtext, &r, why, wlen);
    if (!st) goto done;
    if (st < 200 || st > 299 || !json_text(r.s, "id", job, jlen)) { reason(&r, st, "the job", why, wlen); goto done; }
    free(r.s); r.s = NULL;
    if (o->note) {
        char m[300];
        snprintf(m, sizeof m, "job %s sent to %s; a job may wait in IBM's queue for minutes", job, dev);
        o->note(m);
    }
    for (time_t t0 = time(NULL), said = t0;;) {
        snprintf(url, sizeof url, "%s/jobs/%s", api, job);
        st = http("GET", url, h, NULL, &r, why, wlen);
        if (!st) goto done;
        if (st != 200) { reason(&r, st, job, why, wlen); goto done; }
        char status[64] = "";
        const char *s = strstr(r.s, "\"state\"");
        if (!json_text(s ? s : r.s, "status", status, sizeof status)) json_text(r.s, "status", status, sizeof status);
        if (!strcmp(status, "Completed") || !strcmp(status, "COMPLETED") || !strcmp(status, "completed")) break;
        if (strstr("Failed FAILED failed Cancelled CANCELLED cancelled", status) && status[0]) {
            char rs[300] = "";
            json_text(r.s, "reason", rs, sizeof rs);
            snprintf(why, wlen, "job %s: %s%s%s", job, status, rs[0] ? ": " : "", rs);
            goto done;
        }
        free(r.s); r.s = NULL;
        if (o->note && time(NULL) - said >= 30) {
            char m[200];
            said = time(NULL);
            snprintf(m, sizeof m, "job %s: %s, %ld s", job, status[0] ? status : "waiting", (long)(said - t0));
            o->note(m);
        }
        sleep_s(o->poll_seconds > 0 ? o->poll_seconds : 4);
    }
    free(r.s); r.s = NULL;

    /* 5. the shots: results[0].data.c.samples */
    snprintf(url, sizeof url, "%s/jobs/%s/results", api, job);
    st = http("GET", url, h, NULL, &r, why, wlen);
    if (!st) goto done;
    if (st != 200) { reason(&r, st, job, why, wlen); goto done; }
    {
        const char *p = strstr(r.s, "\"samples\"");
        p = p ? strchr(p, '[') : NULL;
        if (!p) { snprintf(why, wlen, "job %s: the results have no samples", job); goto done; }
        int n = 0;
        for (p++; *p && *p != ']' && n < shots;) {
            if (*p != '"') { p++; continue; }
            p++;
            if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
            uint64_t v = 0;
            for (; *p && *p != '"'; p++) {
                int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;
                if (d >= 0) v = v << 4 | (uint64_t)d;
            }
            if (*p == '"') p++;
            regs[n++] = v;
        }
        if (n != shots) { snprintf(why, wlen, "job %s: %d shots came back, not %d", job, n, shots); goto done; }
    }
    ok = 1;
done:
    free(jobtext);
    free(conf.s);
    free(props.s);
    free(r.s);
    curl_slist_free_all(h);
    curl_global_cleanup();
    return ok;
}
