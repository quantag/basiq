# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Quantag IT Solutions GmbH
"""BASIQ in the browser: the core (../basiq.c) and basiq_web.c built as WebAssembly by clang (no C library, no
Emscripten), put into page.html as base64 with the examples of ../examples. One HTML file; IBM Quantum runs go
through libqarm.js (QNative's JavaScript binding, in qarm/), loaded from the path given as LIBQARM, which compiles
each circuit for the device.

  python3 web/build.py              web/dist/basiq.html, with qarm/ beside it: open it from a local web server
  python3 web/build.py learn DIR    the page for learn.qnative.site/basiq/, written to DIR/index.html
  python3 web/build.py site DIR     the page for docs.qnative.site/basiq/, written to DIR/index.html
"""
import base64
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
QARM = os.path.join(HERE, "qarm")                   # libqarm.js, wasi.js and libqarm.wasm of the QNative release
EXAMPLES = ["coin", "interference", "twins", "penny", "teleport", "grover", "grover3", "grover-steps", "shor", "algorithms", "ibm"]
TITLES = {"coin": "Quantum coin", "interference": "Interference: H twice", "twins": "Entangled twins",
          "penny": "Game: the quantum penny", "teleport": "Teleportation", "grover": "Grover's search: SEARCH", "grover3": "SEARCH among eight numbers", "grover-steps": "Inside SEARCH: PHASE and a BLOCK", "shor": "Shor's algorithm: PERIOD", "algorithms": "MIN, COUNT, AMPEST, COLLISION, SIMON",
          "ibm": "On IBM Quantum (CONFIG)"}

# analytics (with its consent banner) for the page itself, not for a program shown inside a page (?embed)
ANALYTICS = ('<script>if (!/[?&]embed(?:[=&]|$)/.test(location.search)) {var a = document.createElement("script"); '
             'a.src = "../assets/analytics.js"; document.head.appendChild(a);}</script>')
SITE_HEAD = '<script src="../assets/analytics.js"></script>'      # the docs site's editor is never embedded
SITE_FOOT = ('<nav class="about" aria-label="About"><a href="../runtimes/basiq.html">Documentation</a>'
             '<a href="https://learn.qnative.site/bq-first.html">Tutorial</a>'
             '<a href="https://learn.qnative.site/bq-reference.html">Reference</a>'
             '<a href="https://github.com/quantag/basiq">Source</a>'
             '<a href="../index.html">QNative</a><a href="../reference/privacy.html">Privacy</a>'
             '<button type="button" data-consent-open>Cookie settings</button></nav>')
LEARN_HEAD = ANALYTICS
LEARN_FOOT = ('<nav class="about" aria-label="About"><a href="https://docs.qnative.site/runtimes/basiq.html">Documentation</a>'
              '<a href="../bq-first.html">Tutorial</a><a href="../bq-reference.html">Reference</a>'
              '<a href="https://github.com/quantag/basiq">Source</a><a href="../index.html">QNative Learn</a>'
              '<a href="../privacy.html">Privacy</a><button type="button" data-consent-open>Cookie settings</button></nav>')


def wasm():
    clang = shutil.which("clang")
    ld = shutil.which("wasm-ld") or next((shutil.which(f"wasm-ld-{v}") for v in range(30, 13, -1) if shutil.which(f"wasm-ld-{v}")), None)
    if not clang or not ld:
        return None
    out = os.path.join(HERE, "dist", "basiq.wasm")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    cmd = [clang, "--target=wasm32", "-O2", "-std=gnu11", "-nostdlib", "-ffreestanding", "-fno-builtin", "-Wall",
           "-Wextra", "-Werror", "-I", CORE, "-Wl,--no-entry", "-Wl,-z,stack-size=262144", "-o", out,
           os.path.join(CORE, "basiq.c"), os.path.join(HERE, "basiq_web.c")]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode:
        raise SystemExit(p.stderr)
    return open(out, "rb").read()


def page(code, head, foot, libqarm):
    examples = {TITLES[n]: open(os.path.join(CORE, "examples", n + ".baq"), encoding="utf-8").read() for n in EXAMPLES}
    text = open(os.path.join(HERE, "page.html"), encoding="utf-8").read()
    for mark in ("@WASM@", "@EXAMPLES@", "@LIBQARM@", "<!--SITE_HEAD-->", "<!--SITE_FOOT-->"):
        assert text.count(mark) == 1, mark
    text = text.replace("<!--SITE_HEAD-->", head).replace("<!--SITE_FOOT-->", foot)
    text = text.replace("@EXAMPLES@", json.dumps(examples, ensure_ascii=False).replace("</", "<\\/"))
    text = text.replace("@LIBQARM@", libqarm)
    return text.replace("@WASM@", base64.b64encode(code).decode())


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def build(mode=None, where=None):
    code = wasm()
    if code is None:
        return None
    dist = os.path.join(HERE, "dist")
    if os.path.isdir(QARM):
        shutil.copytree(QARM, os.path.join(dist, "qarm"), dirs_exist_ok=True)
    write(os.path.join(dist, "basiq.html"), page(code, "", "", "./qarm/libqarm.js"))
    if mode in ("site", "learn"):
        os.makedirs(where, exist_ok=True)
        head, foot = (SITE_HEAD, SITE_FOOT) if mode == "site" else (LEARN_HEAD, LEARN_FOOT)
        write(os.path.join(where, "index.html"), page(code, head, foot, "../assets/qarm/libqarm.js"))
    return os.path.join(dist, "basiq.html")


if __name__ == "__main__":
    args = sys.argv[1:]
    if args and (args[0] not in ("site", "learn") or len(args) != 2):
        raise SystemExit(__doc__)
    made = build(args[0] if args else None, args[1] if args else None)
    print(made or "skipped: clang with the wasm32 target and wasm-ld are needed")
