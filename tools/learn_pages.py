#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Quantag IT Solutions GmbH
"""The BASIQ tutorial and reference as pages of learn.qnative.site, made from docs/ (the one source).

    python3 tools/learn_pages.py QNATIVE/learn/src/pages     writes one page per document that starts with
                                                            <!-- learn: NAME -->, as NAME.html
    python3 tools/learn_pages.py --check DIR                 fails if a page in DIR differs from what it would write

Needs Python-Markdown (pip install markdown). The documents are GitHub Markdown with four conventions:
  - the first lines are <!-- learn: NAME -->, "# Title" and "> lead" (the page's title and lead);
  - ```baq fences are programs that run in the page, ```text fences are printed output, ```basic fences are code
    shown as it is;
  - <details><summary>...</summary> ... </details> is a solution to open;
  - a question is <!-- quiz ID choice|number ANSWER [TOLERANCE] -->, "**Question.** text", the choices as a
    numbered list (for choice), and <details><summary>Answer</summary> **answer.** why </details>.
    ANSWER is the choice's index from 0, or the number."""
import glob
import html
import os
import re
import sys

import markdown

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(os.path.dirname(HERE), "docs")
LEARN = "https://learn.qnative.site/"


def slug(text):
    """GitHub's anchor of a heading"""
    t = re.sub(r"<[^>]+>", "", text).strip().lower()
    t = re.sub(r"[^\w\- ]", "", t)
    return t.replace(" ", "-")


def names():
    """docs path -> learn page name"""
    out = {}
    for path in sorted(glob.glob(os.path.join(DOCS, "**", "*.md"), recursive=True)):
        m = re.match(r"<!-- learn: ([a-z0-9-]+) -->", open(path, encoding="utf-8").readline())
        if m:
            out[os.path.relpath(path, DOCS)] = m.group(1)
    return out


def links(text, here, pages):
    def fix(m):
        href = m.group(1)
        if href.startswith(LEARN):
            return '="' + href[len(LEARN):] + '"'
        if re.match(r"^[a-z]+:", href) or href.startswith("#"):
            return m.group(0)
        path, _, frag = href.partition("#")
        target = os.path.normpath(os.path.join(os.path.dirname(here), path))
        assert target in pages, f"{here}: link to {href}, which is not a page of the book"
        return '="' + pages[target] + ".html" + ("#" + frag if frag else "") + '"'
    return re.sub(r'="([^"]+)"', lambda m: fix(m) if m.string[max(0, m.start() - 4):m.start()] == "href" else m.group(0), text)


def md(text):
    return markdown.markdown(text, extensions=["tables"], output_format="html")


def inline(text):
    out = md(text).strip()
    return out[3:-4] if out.startswith("<p>") and out.endswith("</p>") and out.count("<p>") == 1 else out


def page(path, pages):
    here = os.path.relpath(path, DOCS)
    lines = open(path, encoding="utf-8").read().split("\n")
    assert lines[1].startswith("# ") and lines[3].startswith("> "), f"{here}: <!-- learn -->, # Title, blank, > lead"
    title, lead, body = lines[1][2:].strip(), inline(lines[3][2:]), "\n".join(lines[4:])
    keep = []

    def hold(htmltext):
        keep.append(htmltext)
        return f"\n\nQBLOCK{len(keep) - 1}QBLOCK\n\n"

    def fence(m):
        lang, code = m.group(1), html.escape(m.group(2), quote=False)
        if lang == "baq":
            return hold(f'<pre class="baq">{code}</pre>')
        if lang == "text":
            return hold(f'<pre class="out">{code}</pre>')
        return hold(f"<pre><code>{code}</code></pre>")

    def quiz(m):
        qid, kind, answer, tol, rest = m.group(1), m.group(2), m.group(3), m.group(4), m.group(5)
        q = re.match(r"\*\*Question\.\*\* (.*?)\n\n(?:((?:\d+\. .*\n)+)\n)?<details><summary>Answer</summary>\n\n\*\*[^*]+\*\* (.*?)\n\n</details>",
                     rest, re.S)
        assert q, f"{here}: quiz {qid} is not in the usual form"
        attrs = f'data-id="{qid}" data-answer="{answer}"' + (f' data-type="number" data-tol="{tol}"' if kind == "number" else "")
        out = f'<div class="quiz" {attrs}>\n<p>{inline(q.group(1))}</p>\n'
        if q.group(2):
            items = [inline(re.sub(r"^\d+\. ", "", x)) for x in q.group(2).strip().split("\n")]
            out += "<ol>" + "".join(f"<li>{x}</li>" for x in items) + "</ol>\n"
        out += f'<p class="quiz__why">{inline(q.group(3))}</p>\n</div>'
        return hold(out)

    def details(m):
        return hold(f'<details class="answer"><summary>{inline(m.group(1))}</summary>\n{render(m.group(2))}\n</details>')

    def render(text):
        text = re.sub(r"```(\w*)\n(.*?)\n```", fence, text, flags=re.S)
        text = re.sub(r"<!-- quiz ([a-z0-9-]+) (choice|number) ([0-9.]+)(?: ([0-9.]+))? -->\n\n(.*?\n</details>)", quiz, text, flags=re.S)
        text = re.sub(r"<details><summary>(.*?)</summary>\n\n(.*?)\n\n</details>", details, text, flags=re.S)
        out = md(text)
        out = re.sub(r"<p>QBLOCK(\d+)QBLOCK</p>", lambda m: keep[int(m.group(1))], out)
        out = re.sub(r"<(h[23])>(.*?)</h[23]>", lambda m: f'<{m.group(1)} id="{slug(m.group(2))}">{m.group(2)}</{m.group(1)}>', out)
        return out.replace("<table>", '<table class="tbl">')

    out = render(body)
    while "QBLOCK" in out:
        out = re.sub(r"<p>QBLOCK(\d+)QBLOCK</p>|QBLOCK(\d+)QBLOCK", lambda m: keep[int(m.group(1) or m.group(2))], out)
    out = links(out, here, pages)
    lead = links(lead, here, pages)
    return pages[here], f"title: {title}\nlead: {lead}\n\n{out.strip()}\n"


def main(argv):
    check = argv[:1] == ["--check"]
    if check:
        argv = argv[1:]
    if len(argv) != 1:
        raise SystemExit(__doc__)
    pages, bad = names(), []
    for rel in pages:
        name, text = page(os.path.join(DOCS, rel), pages)
        target = os.path.join(argv[0], name + ".html")
        if check:
            if not os.path.exists(target) or open(target, encoding="utf-8").read() != text:
                bad.append(name)
        else:
            open(target, "w", encoding="utf-8", newline="\n").write(text)
    if bad:
        raise SystemExit("out of date: " + ", ".join(bad) + " (run python3 tools/learn_pages.py DIR)")
    print(f"{len(pages)} pages " + ("current in " if check else "written to ") + argv[0])


if __name__ == "__main__":
    main(sys.argv[1:])
