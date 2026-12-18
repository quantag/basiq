# BASIQ documentation

BASIQ is a small quantum BASIC for learning: classic BASIC with qubits, gates and measurements, in one `.baq` file,
on a simulator or on a quantum computer of IBM Quantum.

| Document | For whom |
|---|---|
| [The tutorial](tutorial/00-what-is-basiq.md) | People who have never programmed and never met a qubit. Twelve chapters, from `PRINT` to teleportation on IBM Quantum, with questions and their answers |
| [The language reference](reference.md) | Every statement and function, its syntax and an example; operators, the rules of a device, errors, limits |
| [The technical description](technical.md) | How BASIQ works inside: the core, the simulator, a program as a dynamic circuit, the compiler, the IBM Quantum client, the web page, the tests |

## The tutorial

0. [What BASIQ is](tutorial/00-what-is-basiq.md)
1. [Your first program](tutorial/01-first-program.md)
2. [Variables and questions](tutorial/02-variables.md)
3. [Decisions with IF](tutorial/03-decisions.md)
4. [Loops and chance](tutorial/04-loops.md)
5. [The qubit](tutorial/05-qubit.md)
6. [Superposition and RUN](tutorial/06-superposition.md)
7. [Angles and phases](tutorial/07-angles.md)
8. [Entanglement](tutorial/08-entanglement.md)
9. [A game and a search](tutorial/09-game-and-search.md)
10. [Measure, then decide: teleportation](tutorial/10-teleportation.md)
11. [On a real quantum computer](tutorial/11-ibm-quantum.md)

## Read it with programs that run

The same documents are pages of [learn.qnative.site](https://learn.qnative.site/basiq-language.html). There every
program in a `baq` block runs in the page (Run, Compile, a Bloch sphere for `SHOW`), and the questions keep your
score. Here, run a program with the interpreter:

```bash
make
./basiq examples/teleport.baq
```

or paste it into the editor at [learn.qnative.site/basiq/](https://learn.qnative.site/basiq/).

## Writing these documents

These files are the one source. The learn pages are made from them by
[`tools/learn_pages.py`](../tools/learn_pages.py) (`python3 tools/learn_pages.py QNATIVE/learn/src/pages`, with
Python-Markdown), and the tests run every program in a `baq` block. The conventions:

- a document starts with `<!-- learn: NAME -->` (its page), `# Title` and a `> lead` line;
- a `baq` block is a program that runs in the page, a `text` block is printed output, a `basic` block is code shown
  as it is (a fragment, or a program the page should not run);
- a question is `<!-- quiz ID choice|number ANSWER [TOLERANCE] -->`, then `**Question.** ...`, the choices as a
  numbered list, and the answer in `<details><summary>Answer</summary> ... </details>`. ANSWER is the index of the
  right choice from 0, or the number. Never reuse an ID: readers' scores are stored by it.
