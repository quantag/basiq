# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Quantag IT Solutions GmbH
#
#   make              basiq: the interpreter (simulator) and the compiler; a C compiler is all it needs
#   make ibm QNATIVE=/opt/qnative
#                     basiq-ibm: also RUN on IBM Quantum (libcurl, and libqarm of the QNative release in QNATIVE/lib/qarm)
#   make web          web/dist/basiq.html (clang with the wasm32 target and wasm-ld)
#   make test         tests/test_basiq.py
CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra
QNATIVE ?= /opt/qnative
QARMLIB ?= $(QNATIVE)/lib/qarm

basiq: basiq.c basiq.h basiq_main.c
	$(CC) $(CFLAGS) -iquote . basiq.c basiq_main.c -o $@

ibm: basiq-ibm
basiq-ibm: basiq.c basiq.h basiq_main.c basiq_ibm.c basiq_ibm.h
	$(CC) $(CFLAGS) -DBASIQ_IBM -iquote . basiq.c basiq_main.c basiq_ibm.c -L$(QARMLIB) -lqarm \
	    -Wl,-rpath,$(QARMLIB) -lcurl -o $@

web:
	python3 web/build.py

test:
	python3 tests/test_basiq.py

clean:
	rm -rf basiq basiq-ibm web/dist

.PHONY: ibm web test clean
