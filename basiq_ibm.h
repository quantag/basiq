/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2026 Quantag IT Solutions GmbH
 *
 * basiq_ibm.h: a BASIQ program's circuit on IBM Quantum (basiq_ibm.c, libcurl; libqarm compiles the circuit for
 * the device). */
#ifndef BASIQ_IBM_H
#define BASIQ_IBM_H
#include <stddef.h>
#include <stdint.h>
#include "basiq.h"

typedef struct {
    const char *key;            /* IBM Cloud API key */
    const char *crn;            /* the instance's CRN; its 6th field is the region */
    const char *device;         /* "ibm_fez" when empty */
    const char *url;            /* the API instead of https://[REGION.]quantum.cloud.ibm.com/api/v1 (tests) */
    const char *iam_url;        /* instead of https://iam.cloud.ibm.com (tests) */
    double poll_seconds;        /* between two looks at the job, 4 when 0 */
    void (*note)(const char *); /* progress for a person, or NULL */
} basiq_ibm;

/* Runs the circuit: 1 and every shot's classical register in regs (bit k = clbit k), the job's id in job; or 0 and
 * the reason in why. */
int basiq_ibm_run(const basiq_ibm *o, const basiq_gate *gates, int ngates, int qubits, int clbits, int shots,
                  uint64_t *regs, char *job, size_t jlen, char *why, size_t wlen);
#endif
