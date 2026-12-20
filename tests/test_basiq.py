# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Quantag IT Solutions GmbH
"""The tests of BASIQ, the quantum BASIC.

  1. The core and basiq_main.c build with -Wall -Wextra -Werror; every example runs on the simulator with a fixed
     seed and prints what it must (the coin both faces, H twice always 0, the twins always equal, Grover's card 11,
     teleportation always arrived, the penny game always HEADS with either answer).
  2. The language: arithmetic and PRINT's numbers, FOR with STEP and with no turn, GOTO, IF ... THEN line, ELSE,
     variables named like gates, INPUT asked once in RUN, SHOW's text, CONFIG; and errors that name the line.
  3. The rules of a device (CONFIG QPU=IBM): each refused program names its line and the rule.
  4. The compiler: basiq -c writes a C program with the QDCIRC table (conditions as QARM_IF), which builds with
     include/qarm.h and, run on this CPU, teleports in every shot.
  5. The IBM Quantum client (basiq_ibm.c, built with -DBASIQ_IBM and libcurl) against a stand-in of IBM's REST API
     here, with a stand-in of libqarm's qarm_rt_ibm_djob: the token, the device's data, the job, the polls and the
     per-shot registers, read back through the program. Skipped without libcurl. (The run with the real libqarm, its
     compilation for the device checked and simulated by Qiskit, is a test of QNative.)
  6. The web page: basiq.wasm built by clang (no C library) runs in Node.js: teleportation, an INPUT, a SHOW, a
     device run answered with registers; page.html's marks are filled by web/build.py. Skipped without clang/node.
  7. The documentation: every program in a baq block of docs/ runs (INPUT answered 1, 2, 3, ...; the chapter's
     PRNT program fails as the chapter says), and tools/learn_pages.py makes the learn pages. The pages are skipped
     without Python-Markdown.

    python3 tests/test_basiq.py"""
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B = ROOT
EX = os.path.join(B, "examples")


def sh(cmd, **kw):
    p = subprocess.run(cmd, capture_output=True, text=True, **kw)
    assert p.returncode == 0, " ".join(cmd) + "\n" + p.stdout + p.stderr
    return p


def basiq(exe, text, stdin="", seed=1, ok=True, args=()):
    with tempfile.NamedTemporaryFile("w", suffix=".baq", delete=False) as f:
        f.write(text)
    try:
        p = subprocess.run([exe, "--seed", str(seed), *args, f.name], input=stdin, capture_output=True, text=True, timeout=300)
    finally:
        os.remove(f.name)
    assert (p.returncode == 0) == ok, text + "\n" + p.stdout + p.stderr
    return p.stdout if ok else p.stderr


def table(out):
    """RUN's table as {line: count}"""
    rows = {}
    for line in out.splitlines():
        m = re.match(r"\s+(\d+) x  (.*)$", line)
        if m:
            rows[m.group(2)] = int(m.group(1))
    return rows


def example(name):
    return open(os.path.join(EX, name + ".baq"), encoding="utf-8").read()


def examples(exe):
    coin = table(basiq(exe, example("coin")))
    assert set(coin) == {"Heads", "Tails"} and sum(coin.values()) == 100 and min(coin.values()) > 25, coin
    inter = basiq(exe, example("interference"))
    assert "qubit 0: P(1) = 0.5  Bloch x = 1 y = 0 z = 0" in inter and "qubit 0: P(1) = 0  Bloch x = 0 y = 0 z = 1" in inter, inter
    assert table(inter) == {"0": 100}, inter
    twins = table(basiq(exe, example("twins")))
    assert set(twins) == {"Alice: 0  Bob: 0 / Twins!", "Alice: 1  Bob: 1 / Twins!"} and sum(twins.values()) == 1000, twins
    assert table(basiq(exe, example("grover"))) == {"Card: 3": 100}
    g3 = table(basiq(exe, example("grover3")))
    assert set(g3) <= {"Found: 5", "missed"} and g3.get("Found: 5", 0) > 900 and sum(g3.values()) == 1000, g3
    kinds(exe)
    assert table(basiq(exe, example("teleport"))) == {"arrived": 1000}
    alg = basiq(exe, example("algorithms"))
    m = re.search(r"least at 11, count (\d+), mean ([\d.]+), shift 8\ncollision: (\d+) and (\d+) both give (\d+) = (\d+)", alg)
    assert m and abs(int(m.group(1)) - 22) <= 2 and abs(float(m.group(2)) - 4.3125) < 0.3, alg
    assert m.group(3) != m.group(4) and m.group(5) == m.group(6), alg
    shor = table(basiq(exe, example("shor")))
    assert set(shor) <= {"period 4: 15 = 3 x 5", "missed"} and shor.get("period 4: 15 = 3 x 5", 0) > 800, shor
    penny = basiq(exe, example("penny"), stdin="1\n1\n0\n0\n")
    assert penny.count("HEADS. I win again!") == 2 and "You win" not in penny, penny
    print("1) the examples: coin " + str(coin) + ", interference 100 x 0 with two Bloch vectors, twins always equal, "
          "Grover (SEARCH) 100 x card 3, 5 among eight in " + str(g3.get("Found: 5")) + " of 1000, Shor (PERIOD) 15 = 3 x 5 in " + str(shor.get("period 4: 15 = 3 x 5")) + " of 1000, MIN, COUNT, AMPEST, COLLISION and SIMON on the simulator, teleportation 1000 x arrived, the penny game HEADS with both answers")


def kinds(exe):
    """ISA 1.8.1, 3.1: an algorithm statement's variable is a checked answer or -1, never an unchecked measurement;
    MEASURE stays a measurement; COUNT and AMPEST give an estimate and, with a second variable, its bound."""
    # SEARCH INTO checks every shot: only 5 or -1 (the written-out circuit with MEASURE shows other numbers)
    s = table(basiq(exe, "10 QUBITS 3\n20 SEARCH 0 TO 2 WHERE X = 5 INTO N\n30 PRINT N\n40 RUN 2000 TIMES\n"))
    assert set(s) == {"5", "-1"} and 1800 < s["5"] < 1960, s
    m = table(basiq(exe, "10 QUBITS 3\n20 SEARCH 0 TO 2 WHERE X = 5\n30 MEASURE 0 TO 2 INTO N\n40 PRINT N\n50 RUN 2000 TIMES\n"))
    assert "-1" not in m and len(m) > 2 and m["5"] > 1800, m
    # PERIOD: a missed shot is -1, not 0
    p = table(basiq(exe, "10 QUBITS 8\n20 PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R\n30 PRINT R\n40 RUN 1000 TIMES\n"))
    assert set(p) == {"4", "-1"}, p
    # COUNT and AMPEST: the estimate and its bound (2 pi sqrt(a(1-a))/2^t + pi^2/4^t, t = n + 3)
    c = basiq(exe, "10 QUBITS 6\n20 COUNT 0 TO 5 WHERE X MOD 3 = 0 INTO C, E\n30 AMPEST 0 TO 5 OF X MOD 10 INTO M, F\n"
              "40 PRINT C; \" \"; E; \" \"; M; \" \"; F\n")
    C, E, M, F = (float(t) for t in c.split())
    assert abs(C - 22) <= 3 and 0.2 < E < 1 and abs(M - 4.3125) < 0.4 and 0 < F < 0.5, c
    print("   kinds: SEARCH INTO gives 5 or -1 only (" + str(s["5"]) + " of 2000 found), MEASURE after SEARCH shows "
          + str(len(m)) + " different numbers; PERIOD misses are -1; COUNT/AMPEST bounds " + str(E) + ", " + str(F))


LANGUAGE = [
    # (program, stdin, expected output, or None to only check it is in the output)
    ("PRINT 1 + 2 * 3; \" \"; (1 + 2) * 3; \" \"; 2 ^ 10; \" \"; 7 MOD 3; \" \"; -7 / 2; \" \"; 1 / 3\n",
     "", "7 9 1024 1 -3.5 0.333333\n"),
    ("10 FOR I = 10 TO 1 STEP -3\n20 PRINT I;\n30 NEXT I\n40 PRINT\n50 FOR J = 5 TO 1\n60 PRINT \"never\"\n70 NEXT\n80 PRINT \"done\"\n",
     "", "10741\ndone\n"),
    ("10 X = 2 : T = 3\n20 IF X * T = 6 THEN 50\n30 PRINT \"no\"\n40 END\n50 PRINT \"X*T is \"; X * T\n", "", "X*T is 6\n"),
    ("10 N = 0\n20 N = N + 1\n30 IF N < 5 THEN GOTO 20\n40 IF N = 5 THEN PRINT \"five\" ELSE PRINT \"not\"\n", "", "five\n"),
    ("10 PRINT \"a\", \"b\"\n20 PRINT INT(3.7); ABS(-2); SQR(16); SIN(90); COS(180)\n", "", "a         b\n3241-1\n"),
    ("10 INPUT \"How many\"; K\n20 QUBITS 1\n30 RY 0, K\n40 MEASURE 0 INTO C\n50 PRINT C\n60 RUN 50 TIMES\n",
     "180\n", "How many? 50 runs on the simulator:\n  50 x  1\n"),
    ("10 QUBITS 2\n20 H 0\n30 SHOW\n", "", "00 ##########.......... 50%\n01 ##########.......... 50%\n"),
    ("10 CONFIG (QPU=SIM, SHOTS=20)\n20 QUBITS 1\n30 X 0\n40 MEASURE 0 INTO A\n50 PRINT A\n60 RUN\n", "",
     "20 runs on the simulator:\n  20 x  1\n"),
    ("10 QUBITS 1\n20 MEASURE 0 INTO A\n30 PRINT \"in\"\n40 RUN 3 TIMES\n50 PRINT \"after: \"; A\n", "",
     "3 runs on the simulator:\n  3 x  in\nafter: 0\n"),
    # ranges, PHASE, BLOCK and CALL
    ("10 QUBITS 3\n20 X 0 TO 2\n30 RESET 1 TO 1\n40 MEASURE 0 TO 2 INTO N\n50 PRINT N\n", "", "5\n"),
    ("10 QUBITS 2\n20 H 0 TO 1\n30 PHASE 0 TO 1 WHERE X = 3\n40 H 0 TO 1 : PHASE 0 TO 1 WHERE X = 0 : H 0 TO 1\n"
     "50 MEASURE 0 TO 1 INTO N\n60 PRINT N\n70 RUN 200 TIMES\n", "", "200 runs on the simulator:\n  200 x  3\n"),
    ("10 QUBITS 2\n20 SEARCH 0 TO 1 WHERE X = 1 INTO N\n30 PRINT N\n40 RUN 300 TIMES\n", "", "300 runs on the simulator:\n  300 x  1\n"),
    ("10 QUBITS 2\n20 SEARCH 0 TO 1 WHERE X = 2\n30 MEASURE 0 TO 1 INTO N\n40 PRINT N\n50 RUN 100 TIMES\n", "",
     "100 runs on the simulator:\n  100 x  2\n"),
    ("PRINT 7 ^ 100 MOD 15; \" \"; 3 ^ 200 MOD 1000003; \" \"; GCD(48, 18); \" \"; GCD(-7, 0)\n", "", "1 333986 6 7\n"),
    ("10 QUBITS 4\n20 BV 0 TO 3 WHERE ((X MOD 2) + INT(X / 4) MOD 2) MOD 2 = 1 INTO S\n30 PRINT S\n40 RUN 100 TIMES\n", "",
     "100 runs on the simulator:\n  100 x  5\n"),
    ("10 QUBITS 3\n20 BV 0 TO 2 WHERE INT(X / 2) MOD 2 = 0 INTO S\n30 PRINT S\n", "", "2\n"),
    ("10 QUBITS 3\n20 PERIOD 0 TO 2 OF 5 INTO R\n30 PRINT R\n40 RUN 50 TIMES\n", "", "50 runs on the simulator:\n  50 x  1\n"),
    ("10 X = 7\n20 BLOCK B\n30 PRINT \"in \"; X\n40 END BLOCK\n50 CALL B 2 TIMES\n60 CALL B 0\n70 PRINT \"out\"\n", "",
     "in 7\nin 7\nout\n"),
    ("10 QUBITS 1\n20 BLOCK FLIP\n30 X 0\n40 END BLOCK\n50 CALL FLIP 3\n60 MEASURE 0 INTO A\n70 PRINT A\n", "", "1\n"),
]
ERRORS = [
    ("10 QUBITS 2\n20 H 2\n", "line 20: qubits are numbered 0 to 1"),
    ("10 H 0\n", "line 10: QUBITS n is needed before the first gate"),
    ("10 GOTO 99\n", "line 10: there is no line 99"),
    ("10 PRINT \"open\n", "line 10: a text in quotes has no closing"),
    ("10 QUBITS 13\n", "line 10: the simulator takes 1 to 12 qubits"),
    ("10 NEXT\n", "line 10: NEXT without FOR"),
    ("10 FOO 1\n", "line 10: unknown statement: FOO"),
    ("10 RUN\n20 RUN\n", "line 20: only one RUN in a program"),
    ("10 CONFIG QPU=DWAVE\n", "CONFIG: QPU is IBM or SIM"),
    ("10 PRINT 1 / 0\n", "line 10: division by zero"),
    ("10 QUBITS 1\n20 CNOT 0, 0\n", "line 20: CNOT needs two different qubits"),
    ("10 PRINT 1\n10 PRINT 2\n", "this line number is used twice"),
    ("10 PRINT 1\n30 PRINT 3\n20 PRINT 2\n", "line 20: line numbers must grow from top to bottom"),
    ("10 QUBITS 2\n20 CNOT 0 TO 1, 1\n", "line 20: CNOT takes two qubits, not a range"),
    ("10 QUBITS 3\n20 H 2 TO 0\n", "line 20: a range of qubits goes up: 0 TO 2"),
    ("10 QUBITS 2\n20 PHASE 0 TO 1\n", "line 20: PHASE 0 TO 2 WHERE X = 5: WHERE is missing, such as WHERE X = 5"),
    ("10 CALL NOPE\n", "line 10: CALL needs the name of a BLOCK"),
    ("10 QUBITS 3\n20 SEARCH 0 TO 2 WHERE X > 9 INTO N\n", "line 20: SEARCH: no X from 0 to 7 makes the condition true"),
    ("10 QUBITS 2\n20 SEARCH 0 TO 1 INTO N\n", "line 20: SEARCH 0 TO 2 WHERE X = 5: WHERE is missing"),
    ("10 QUBITS 4\n20 PERIOD 0 TO 3 INTO R\n", "line 20: PERIOD 0 TO 7 OF 7 ^ X MOD 15 INTO R: OF is missing"),
    ("10 QUBITS 4\n20 PERIOD 0 TO 3 OF X * X INTO R\n", "line 20: PERIOD: the function has no period below 16"),
    ("10 QUBITS 4\n20 PERIOD 0 TO 3 OF X MOD 4\n", "line 20: PERIOD needs INTO and a variable for the period"),
    ("10 QUBITS 4\n20 PERIOD 0 OF X MOD 4 INTO R\n", "line 20: PERIOD takes at least 2 qubits"),
    ("10 QUBITS 3\n20 BV 0 TO 2 WHERE X = 3 INTO S\n", "line 20: BV: the condition is not the parity of some of X's bits"),
    ("10 QUBITS 3\n20 BV 0 TO 2 WHERE X MOD 2 = 1\n", "line 20: BV needs INTO and a variable for the hidden string"),
    ("10 QUBITS 3\n20 COLLISION 0 TO 2 OF X INTO P, Q\n", "line 20: COLLISION: no two X from 0 to 7 have the same value"),
    ("10 QUBITS 3\n20 SIMON 0 TO 2 OF X INTO S\n", "line 20: SIMON: the function has no S with f(X) = f(X XOR S) for every X"),
    ("10 QUBITS 3\n20 COLLISION 0 TO 2 OF X MOD 4 INTO P\n", "line 20: COLLISION needs INTO and two variables"),
    ("10 QUBITS 3\n20 AMPEST 0 TO 2 OF X - 3 INTO M\n", "line 20: AMPEST: g must be a whole number, not negative"),
    ("10 BLOCK A\n20 PRINT 1\n", "line 10: BLOCK without END BLOCK"),
    ("10 BLOCK A\n20 BLOCK B\n30 END BLOCK\n", "line 20: a BLOCK cannot stand inside another"),
    ("10 BLOCK A\n20 CALL A\n30 END BLOCK\n40 CALL A\n", "too many CALLs inside each other"),
]
DEVICE = "10 CONFIG QPU=IBM, KEY=\"k\", CRN=\"c\"\n"
DEVICE_ERRORS = [
    ("20 QUBITS 2\n30 MEASURE 0 INTO A\n40 RY 1, A * 90\n50 MEASURE 1 INTO B\n60 RUN 10 TIMES\n",
     "line 40: on a device, an angle cannot come from a measurement"),
    ("20 QUBITS 2\n30 MEASURE 0 INTO A\n40 IF A = 1 THEN X 1 : PRINT \"x\"\n50 MEASURE 1 INTO B\n60 RUN 10 TIMES\n",
     "line 40: on a device, IF on a measurement may choose gates or printing"),
    ("20 QUBITS 2\n30 MEASURE 0 INTO A\n40 IF A = 1 THEN GOTO 30\n50 RUN 10 TIMES\n",
     "line 40: on a device, IF on a measurement may choose gates or printing, not both, and not jump"),
    ("20 QUBITS 2\n30 MEASURE 0 INTO A\n40 IF A > 0 THEN X 1\n50 MEASURE 1 INTO B\n60 RUN 10 TIMES\n",
     "line 40: on a device, a gate can depend on measurements only as IF A = 1 THEN"),
    ("20 QUBITS 2\n30 MEASURE 0 INTO A\n40 FOR I = 1 TO A\n50 X 1\n60 NEXT\n70 MEASURE 1 INTO B\n80 RUN 10 TIMES\n",
     "line 40: on a device, a loop cannot depend on a measurement"),
    ("20 QUBITS 3\n30 MIN 0 TO 2 OF X INTO V\n40 RUN 10 TIMES\n", "line 30: MIN runs on the simulator only"),
    ("20 QUBITS 3\n30 COUNT 0 TO 2 WHERE X > 3 INTO C\n40 RUN 10 TIMES\n", "line 30: COUNT runs on the simulator only"),
    ("20 QUBITS 2\n30 H 0\n40 RUN 10 TIMES\n", "nothing is measured before RUN"),
    ("20 QUBITS 3\n30 MEASURE 0 INTO A\n40 MEASURE 1 INTO B\n50 MEASURE 2 INTO C\n60 IF A = 1 AND C = 1 THEN X 2\n70 RUN 5 TIMES\n",
     "line 60: on a device, a gate can depend on measurements only as IF A = 1 THEN (or A = 1 AND B = 0, measured one after the other)"),
    ("20 QUBITS 3\n30 MEASURE 2 INTO A\n40 PHASE 0 TO 1 WHERE X = A\n50 RUN 5 TIMES\n",
     "line 40: on a device, the condition of WHERE cannot depend on a measurement"),
    ("20 QUBITS 3\n25 BLOCK F\n26 X 1\n27 END BLOCK\n30 MEASURE 2 INTO A\n40 IF A = 1 THEN CALL F\n50 RUN 5 TIMES\n",
     "line 40: on a device, IF on a measurement may choose gates or printing"),
]


def language(exe):
    for prog, stdin, want in LANGUAGE:
        got = basiq(exe, prog, stdin=stdin)
        assert got == want, f"{prog}\nwant {want!r}\ngot  {got!r}"
    for prog, want in ERRORS:
        got = basiq(exe, prog, ok=False)
        assert want in got, f"{prog}\nwant {want!r}\ngot  {got!r}"
    print(f"2) the language: {len(LANGUAGE)} programs print exactly what they must (numbers, FOR, GOTO, IF ... THEN "
          f"line, ELSE, INPUT once in RUN, SHOW, CONFIG); {len(ERRORS)} wrong ones refused, naming the line")
    for prog, want in DEVICE_ERRORS:
        got = basiq(exe, DEVICE + prog, ok=False)
        assert want in got, f"{prog}\nwant {want!r}\ngot  {got!r}"
    plain = basiq(exe, DEVICE + example("twins").split("\n", 1)[1], ok=False)
    assert "built without IBM Quantum" in plain, plain
    print(f"3) the rules of a device: {len(DEVICE_ERRORS)} programs refused with their line and rule; a valid one "
          "reaches the device step (this build has no IBM client, and says so)")


def compiler(exe, d):
    c = os.path.join(d, "tele.c")
    with tempfile.NamedTemporaryFile("w", suffix=".baq", delete=False) as f:
        f.write(example("teleport"))
    sh([exe, "-c", f.name, "-o", c])
    os.remove(f.name)
    text = open(c).read()
    assert "{1, 2, 0, 0, 0x80000101u, 0}" in text and "X 2, IF M2 = 1" in text, text      # X 2 IF bit 1 = 1
    assert "{3, 2, 0, 0, 0x80000100u, 0}" in text and "Z 2, IF M1 = 1" in text, text
    sh([os.environ.get("CC", "cc"), "-O1", "-iquote", os.path.join(ROOT, "include"), c, "-o", os.path.join(d, "tele"), "-lm"])
    out = sh([os.path.join(d, "tele")]).stdout
    rows = re.findall(r"(\d+) x M1 = (\d)  M2 = (\d)  BOB = (\d)", out)
    assert len(rows) == 4 and all(r[3] == "0" for r in rows) and sum(int(r[0]) for r in rows) == 1000, out
    # PHASE as gates (CX ladders with RZ), blocks written out: the compiled circuit finds what the simulator finds
    four = example("grover-steps").replace("0 TO 2", "0 TO 3").replace("QUBITS 3", "QUBITS 4").replace(
        "X = 5 ", "X * X MOD 15 = 4 ").replace("GROVER 2 TIMES", "GROVER")
    search4 = "10 QUBITS 4\n20 SEARCH 0 TO 3 WHERE X * X MOD 15 = 4 INTO N\n30 PRINT N\n40 RUN 1000 TIMES\n"
    for prog, want in ((example("grover-steps"), {5}), (example("grover3"), {5}), (four, {2, 7, 8, 13}), (search4, {2, 7, 8, 13})):
        src, cs = os.path.join(d, "g.baq"), os.path.join(d, "g.c")
        open(src, "w").write(prog)
        sh([exe, "-c", src, "-o", cs])
        sh([os.environ.get("CC", "cc"), "-O1", "-iquote", os.path.join(ROOT, "include"), cs, "-o", os.path.join(d, "g"), "-lm"])
        found = {}
        for count, bits in re.findall(r"(\d+) x ((?:N\.\d = \d\s*)+)", sh([os.path.join(d, "g")]).stdout):
            v = sum(int(b) << int(q) for q, b in re.findall(r"\.(\d+) = (\d)", bits))
            found[v] = found.get(v, 0) + int(count)
        if len(want) == 1:
            assert found.get(5, 0) > 900, found                       # 2 rounds on 8: 94.5 %
        else:
            assert set(found) == want and min(found.values()) > 150, found
        sim = table(basiq(exe, prog))
        assert {int(k.split()[-1]) for k, c in sim.items() if c > 100} == want, sim
    # PERIOD as gates (H, the phase oracle as CX ladders with RZ, the Fourier transform): the measured k (bit
    # 7 - m on qubit m) are multiples of 256 / 4, as Shor's period 4 of 7^X MOD 15 gives
    cs = os.path.join(d, "s.c")
    sh([exe, "-c", os.path.join(EX, "shor.baq"), "-o", cs])
    sh([os.environ.get("CC", "cc"), "-O1", "-iquote", os.path.join(ROOT, "include"), cs, "-o", os.path.join(d, "s"), "-lm"])
    ks = {}
    for count, bits in re.findall(r"(\d+) x ((?:R\.\d = \d\s*)+)", sh([os.path.join(d, "s")]).stdout):
        k = sum(int(b) << (7 - int(q)) for q, b in re.findall(r"\.(\d+) = (\d)", bits))
        ks[k] = ks.get(k, 0) + int(count)
    assert set(ks) <= {0, 64, 128, 192} and sum(ks.values()) == 1000 and ks.get(0, 0) < 200, ks
    # BV as gates: H, the oracle as PHASE writes it, H: every shot measures the hidden string 5
    bvs, bvc = os.path.join(d, "bv.baq"), os.path.join(d, "bv.c")
    open(bvs, "w").write("10 QUBITS 4\n20 BV 0 TO 3 WHERE ((X MOD 2) + INT(X / 4) MOD 2) MOD 2 = 1 INTO S\n30 PRINT S\n40 RUN 100 TIMES\n")
    sh([exe, "-c", bvs, "-o", bvc])
    sh([os.environ.get("CC", "cc"), "-O1", "-iquote", os.path.join(ROOT, "include"), bvc, "-o", os.path.join(d, "bv"), "-lm"])
    bo = sh([os.path.join(d, "bv")]).stdout
    assert "100 x S.0 = 1  S.1 = 0  S.2 = 1  S.3 = 0" in bo, bo
    bad = subprocess.run([exe, "-c", os.path.join(EX, "penny.baq")], capture_output=True, text=True)
    assert bad.returncode == 1 and "the compiler needs the value in the program" in bad.stderr, bad.stderr
    print("4) basiq -c: teleportation as a QDCIRC table (the corrections conditioned with QARM_IF) in a C program, "
          "built with include/qarm.h: the state arrived in all 1000 shots; Grover with PHASE and a BLOCK and with SEARCH as gates finds 5 of 8, "
          "and the 4 roots of X*X MOD 15 = 4, as the simulator does; Shor (PERIOD) measures only multiples of 64 on 8 qubits; BV gives its hidden string 5 in every shot; INPUT refused by the compiler")


STUB_LIBQARM = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef struct { uint32_t qubits, gates, clbits, flags; const void *g; } dc;
char *qarm_rt_ibm_djob(const dc *c, int shots, const char *device, const char *conf, const char *props, int *twoq)
{
    char *s = malloc(300);
    *twoq = 1;
    snprintf(s, 300, "{\"program_id\": \"sampler\", \"backend\": \"%s\", \"stub\": [%u, %u, %u, %d, %d, %d]}",
             device, c->qubits, c->gates, c->clbits, shots, strstr(conf, "fake-configuration") != NULL,
             strstr(props, "fake-properties") != NULL);
    return s;
}
const char *qarm_lib_last_message(void) { return ""; }
"""


class FakeIBM:
    """IBM's REST API as basiq_ibm.c uses it; every shot measures A = shot % 2, B = A"""
    KEY, CRN = "test-key", "crn:v1:bluemix:public:quantum-computing:eu-de:a/0123:inst::"

    def __init__(self):
        import http.server
        import threading
        fake = self
        self.log, self.polls, self.job = [], 0, None

        class H(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def reply(self, code, obj):
                body = json.dumps(obj).encode()
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def handle_any(self, method):
                n = int(self.headers.get("Content-Length") or 0)
                data = self.rfile.read(n).decode() if n else ""
                fake.log.append((method, self.path))
                if self.path == "/identity/token":
                    ok = method == "POST" and "apikey=" + FakeIBM.KEY in data and "grant_type=urn%3Aibm" in data
                    return self.reply(200 if ok else 400, {"access_token": "tok", "expires_in": 3600} if ok
                                      else {"errorMessage": "bad key"})
                if (self.headers.get("Authorization") != "Bearer tok" or self.headers.get("Service-CRN") != FakeIBM.CRN
                        or not self.headers.get("IBM-API-Version")):
                    return self.reply(401, {"errors": [{"message": "not signed in"}]})
                if self.path == "/api/v1/backends/ibm_test/configuration":
                    return self.reply(200, {"fake-configuration": 1})
                if self.path == "/api/v1/backends/ibm_test/properties":
                    return self.reply(200, {"fake-properties": 1})
                if self.path == "/api/v1/jobs" and method == "POST":
                    fake.job = json.loads(data)
                    return self.reply(200, {"id": "job-1", "backend": "ibm_test"})
                if self.path == "/api/v1/jobs/job-1":
                    fake.polls += 1
                    return self.reply(200, {"id": "job-1", "state": {"status": "Completed" if fake.polls > 2 else "Queued"}})
                if self.path == "/api/v1/jobs/job-1/results":
                    shots = fake.job["stub"][3]
                    return self.reply(200, {"results": [{"data": {"c": {"samples": [hex(3 * (i % 2)) for i in range(shots)]}}}]})
                return self.reply(404, {"errors": [{"message": "no such path " + self.path}]})

            def do_GET(self):
                self.handle_any("GET")

            def do_POST(self):
                self.handle_any("POST")

        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
        self.url = f"http://127.0.0.1:{self.server.server_address[1]}"
        threading.Thread(target=self.server.serve_forever, daemon=True).start()


def ibm(d):
    cc = os.environ.get("CC", "cc")
    stub = os.path.join(d, "stub.c")
    open(stub, "w").write(STUB_LIBQARM)
    exe = os.path.join(d, "basiq-ibm")
    p = subprocess.run([cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-DBASIQ_IBM", "-iquote", B,
                        os.path.join(B, "basiq.c"), os.path.join(B, "basiq_main.c"), os.path.join(B, "basiq_ibm.c"),
                        stub, "-lcurl", "-o", exe], capture_output=True, text=True)
    if p.returncode:
        print("5) skipped: no libcurl to build the IBM client with (" + p.stderr.strip().splitlines()[-1][:80] + ")")
        return
    f = FakeIBM()
    try:
        head = (f'5 CONFIG QPU=IBM, KEY="{f.KEY}", CRN="{f.CRN}", DEVICE="ibm_test", URL="{f.url}/api/v1", '
                f'IAM_URL="{f.url}", POLL_SECONDS=0.01\n')
        out = basiq(exe, head + example("twins"))
        assert out.startswith("1000 runs on IBM Quantum (ibm_test, job job-1):"), out
        assert table(out) == {"Alice: 0  Bob: 0 / Twins!": 500, "Alice: 1  Bob: 1 / Twins!": 500}, out
        assert f.job["stub"] == [2, 4, 2, 1000, 1, 1] and f.polls == 3, f.job
        out = basiq(exe, head + "10 QUBITS 2\n20 H 0 TO 1\n30 MEASURE 0 TO 1 INTO N\n40 PRINT \"N = \"; N\n50 RUN 1000 TIMES\n")
        assert table(out) == {"N = 0": 500, "N = 3": 500}, out          # the stand-in's registers: 0, 3, 0, 3...
        bad = basiq(exe, head.replace(f.KEY, "wrong") + example("twins"), ok=False)
        assert "IBM Cloud refused the KEY" in bad and "bad key" in bad, bad
    finally:
        f.server.shutdown()
    print("5) the IBM Quantum client against a stand-in of IBM's API: token, the device's configuration and "
          "properties handed to libqarm, the job sent, polled until Completed, 1000 registers read back through the "
          "program; a wrong key refused with IBM's message")


NODE_TEST = r"""
const fs = require('fs');
const [wasm, tele, inp, show] = process.argv.slice(2);
(async () => {
  let out = '', x, mem;
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasm), { env: { basiq_write: (p, n) => { out += Buffer.from(new Uint8Array(mem.buffer, p, n)).toString(); } } });
  x = instance.exports; mem = x.memory; x.bw_init(7, 0);
  const load = (s) => { const b = Buffer.from(s); new Uint8Array(mem.buffer).set(b, x.bw_text()); return x.bw_load(b.length); };
  const run = (answers = [], device = null) => {
    out = '';
    for (;;) {
      const rc = x.bw_run();
      if (rc === 0) return out;
      if (rc === 4 || rc === 2) continue;
      if (rc === 1) { x.bw_input(answers.shift()); continue; }
      if (rc === 3) { device(); continue; }
      throw new Error('error ' + rc);
    }
  };
  const res = {};
  if (load(tele)) throw new Error('load');
  res.tele = run();
  if (load(inp)) throw new Error('load');
  res.input = run([3]);
  if (load(show)) throw new Error('load');
  res.show = run();
  res.bloch = Array.from(new Float64Array(mem.buffer, x.bw_show_bloch(), 3));
  // a device run answered here: every shot's register says A = 1, B = 1
  if (load('5 CONFIG QPU=IBM\n' + fs.readFileSync(process.argv[6], 'utf8'))) throw new Error('load');
  res.device = run([], () => {
    res.gates = x.bw_ngates(); res.clbits = x.bw_clbits(); res.shots = x.bw_shots();
    const regs = new BigUint64Array(mem.buffer, x.bw_regs(), 10);
    for (let i = 0; i < 10; i++) regs[i] = 3n;
    const l = Buffer.from('a test device\0'); new Uint8Array(mem.buffer).set(l, x.bw_label());
    x.bw_results(10);
  });
  console.log(JSON.stringify(res));
})().catch((e) => { console.error(e); process.exit(1); });
"""


def web(d):
    sys.path.insert(0, os.path.join(B, "web"))
    import build as webbuild
    made = webbuild.build("learn", os.path.join(d, "learn"))
    node = shutil.which("node")
    if not made or not node:
        print("6) skipped: " + ("no clang with wasm32 and wasm-ld" if not made else "no node"))
        return
    page = open(made, encoding="utf-8").read()
    assert "@WASM@" not in page and "@EXAMPLES@" not in page and "Teleportation" in page and "./qarm/libqarm.js" in page
    learn = open(os.path.join(d, "learn", "index.html"), encoding="utf-8").read()
    assert "../assets/qarm/libqarm.js" in learn and "../bq-reference.html" in learn
    js = os.path.join(d, "t.js")
    open(js, "w").write(NODE_TEST)
    twins = os.path.join(d, "twins.baq")
    open(twins, "w").write("20 QUBITS 2\n30 H 0\n40 CNOT 0, 1\n50 MEASURE 0 INTO A\n60 MEASURE 1 INTO B\n70 PRINT A; B\n80 RUN 10 TIMES\n")
    r = json.loads(sh([node, js, os.path.join(B, "web", "dist", "basiq.wasm"), example("teleport"),
                       "10 INPUT \"n\"; N\n20 PRINT N * 2\n", "10 QUBITS 1\n20 H 0\n30 SHOW 0\n", twins]).stdout)
    assert r["tele"] == "1000 runs on the simulator:\n  1000 x  arrived\n", r
    assert r["input"] == "n? 6\n", r
    assert "qubit 0: P(1) = 0.5" in r["show"] and abs(r["bloch"][0] - 1) < 1e-12, r
    assert r["gates"] == 4 and r["clbits"] == 2 and r["shots"] == 10, r
    assert r["device"] == "10 runs on a test device:\n  10 x  11\n", r
    print("6) the web page: basiq.wasm (" + str(os.path.getsize(os.path.join(B, "web", "dist", "basiq.wasm")))
          + " bytes, no C library) in Node.js: teleportation, INPUT, SHOW's Bloch vector, a device run answered with "
          "registers; the page for learn.qnative.site")


def docs(exe, d):
    """Every program in a baq block of docs/ runs (the two that show an error, as that error), and the learn pages
    are made from docs/."""
    progs, ibm_lines = 0, 0
    for f in sorted(glob.glob(os.path.join(B, "docs", "**", "*.md"), recursive=True)):
        for m in re.finditer(r"```baq\n(.*?)```", open(f, encoding="utf-8").read(), re.S):
            text = m.group(1)
            if re.search(r"QPU\s*=\s*IBM", text, re.I):
                ibm_lines += 1
                continue
            progs += 1
            p = os.path.join(d, "doc.baq")
            open(p, "w", encoding="utf-8").write(text)
            r = subprocess.run([exe, "--seed", "1", p], input="".join(f"{k}\n" for k in range(1, 101)),
                               capture_output=True, text=True, timeout=30)
            if "PRNT" in text:
                assert r.returncode and "unknown statement: PRNT" in r.stderr, (f, r.stderr)
            else:
                assert r.returncode == 0, f"{os.path.relpath(f, B)}:\n{text}\n{r.stderr}"
    try:
        import markdown  # noqa: F401
    except ImportError:
        print(f"7) the documentation: {progs} programs of docs/ run; learn pages skipped (pip install markdown)")
        return
    out = os.path.join(d, "learn-pages")
    os.mkdir(out)
    sh([sys.executable, os.path.join(B, "tools", "learn_pages.py"), out])
    pages = os.listdir(out)
    quizzes = sum(open(os.path.join(out, n), encoding="utf-8").read().count('class="quiz"') for n in pages)
    print(f"7) the documentation: {progs} programs of docs/ run ({ibm_lines} for IBM Quantum not sent), "
          f"{len(pages)} learn pages made with {quizzes} questions")


def main():
    with tempfile.TemporaryDirectory() as d:
        exe = os.path.join(d, "basiq")
        cc = os.environ.get("CC", "cc")
        sh([cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-iquote", B, os.path.join(B, "basiq.c"),
            os.path.join(B, "basiq_main.c"), "-o", exe])
        examples(exe)
        language(exe)
        compiler(exe, d)
        ibm(d)
        web(d)
        docs(exe, d)
    print("PASS")


if __name__ == "__main__":
    main()
