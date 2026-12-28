"""The selection differential's cases: a `Selection`, its cursor and its ranges.

One case is a page with a tree of blocks, two hosts a question may empty, and a
programme of selection questions. Each question starts from a cleared selection,
does one thing with it, and answers with a string — so the order the questions run
in never carries meaning — and each is wrapped, so a throw is an answer.

The lane does not ask what `toString()` makes of a selection that crosses a block
boundary: jsdom 31.0.0 concatenates the blocks' text and Chromium 158.0.0 puts a
blank line between them, so there is no expectation to grade. The same is true of
`direction` (jsdom has no such property) and of `containsNode(node, true)` (the two
disagree about a node a selection only partly covers). Those three are the lane's
exclusions, and each question that could reach one stays inside a single text node.
"""

from __future__ import annotations

import argparse
import json
import random

CANARY = (("canary", "cssText", "margin-top: 7px;"),
          ("canary-off", "cssText", ""),
          ("canary-off", "length", "0"))

CANARY_HTML = '<div id="canary" style="margin-top: 7px"></div><div id="canary-off"></div>'

CANARY_CODE = (
    "OUT('canary:cssText | hits=' + document.getElementById('canary').style.cssText);",
    "OUT('canary-off:cssText | hits=' + document.getElementById('canary-off').style.cssText);",
    "OUT('canary-off:length | hits=' + document.getElementById('canary-off').style.length);",
)

HELPERS = (
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
    "function el(i) { return document.getElementById(i); }",
    # `st()` is the one way a question gets a selection: cleared first, so no
    # question sees what the one before it left behind.
    "function st() { var s = window.getSelection(); if (s) s.removeAllRanges(); return s; }",
    "function spot(s) { return String(s.anchorNode ? s.anchorNode.nodeName : 'null') + '@'"
    " + s.anchorOffset + '-' + String(s.focusNode ? s.focusNode.nodeName : 'null') + '@'"
    " + s.focusOffset; }",
    "function state(s) { return s.rangeCount + ' ' + String(s.isCollapsed) + ' '"
    " + String(s.type) + ' ' + JSON.stringify(String(s.toString())) + ' ' + spot(s); }",
)

#: The trees. Every shape has `r`, `a` (whose text is `one`), `b` (whose text is
#: `two`) and `c` (a block with text, a nested `<b>`, and text again), so a question
#: that names them is a question in every case; what changes is what is between the
#: blocks — nothing, a comment, or a text node.
SHAPES = [
    {"group": "flat", "text": '<p id="a">one</p><p id="b">two</p><p id="c">one<b>x</b>two</p>'},
    {"group": "comment-between", "text": '<p id="a">one</p><!--k--><p id="b">two</p>'
                                         '<p id="c">one<b>x</b>two</p>'},
    {"group": "text-between", "text": '<p id="a">one</p>mid<p id="b">two</p>'
                                      '<p id="c">one<b>x</b>two</p>'},
]

HOSTS = '<div id="m0">alpha</div><div id="m1">alpha</div>'

READS: list[tuple[str, str]] = [
    ("empty-state", "var s = st(); return state(s);"),
    ("same-object", "return String(window.getSelection() === document.getSelection());"),
    ("all-children", "var s = st(); s.selectAllChildren(el('r'));"
                     " return s.rangeCount + ' ' + spot(s) + ' ' + String(s.type);"),
    ("collapse", "var s = st(); s.collapse(el('b').firstChild, 1);"
                 " return spot(s) + ' ' + String(s.isCollapsed) + ' ' + String(s.type)"
                 " + ' ' + JSON.stringify(String(s.toString()));"),
    ("base-extent", "var s = st(); s.setBaseAndExtent(el('c').firstChild, 1,"
                    " el('c').lastChild, 1);"
                    " return spot(s) + ' ' + JSON.stringify(String(s.toString()))"
                    " + ' ' + String(s.type);"),
    ("base-extent-back", "var s = st(); s.setBaseAndExtent(el('c').lastChild, 2,"
                         " el('c').firstChild, 1);"
                         " return spot(s) + ' ' + JSON.stringify(String(s.toString()))"
                         " + ' ' + String(s.type);"),
    ("extend", "var s = st(); s.collapse(el('c').firstChild, 1);"
               " s.extend(el('c').lastChild, 2);"
               " return spot(s) + ' ' + JSON.stringify(String(s.toString()));"),
    ("focus-before-anchor", "var s = st(); s.setBaseAndExtent(el('b').firstChild, 2,"
                            " el('a').firstChild, 1);"
                            " return s.anchorNode.parentNode.id + ' '"
                            " + s.focusNode.parentNode.id + ' ' + s.anchorOffset + ' '"
                            " + s.focusOffset;"),
    ("string-one-node", "var s = st(); s.selectAllChildren(el('a').firstChild);"
                        " return JSON.stringify(String(s.toString())) + ' '"
                        " + s.anchorNode.nodeName + ' ' + s.focusOffset;"),
    ("string-partial", "var s = st(); s.setBaseAndExtent(el('a').firstChild, 1,"
                       " el('a').firstChild, 3);"
                       " return JSON.stringify(String(s.toString()));"),
    ("string-nested", "var s = st(); s.setBaseAndExtent(el('c').firstChild, 1,"
                      " el('c').lastChild, 2);"
                      " return JSON.stringify(String(s.toString()));"),
    ("collapse-to-start", "var s = st(); s.setBaseAndExtent(el('c').firstChild, 0,"
                          " el('c').lastChild, 2); s.collapseToStart();"
                          " return spot(s) + ' ' + String(s.isCollapsed);"),
    ("collapse-to-end", "var s = st(); s.setBaseAndExtent(el('c').firstChild, 0,"
                        " el('c').lastChild, 2); s.collapseToEnd();"
                        " return spot(s) + ' ' + String(s.isCollapsed);"),
    ("type-progression", "var s = st(); var none = String(s.type);"
                         " s.collapse(el('a').firstChild, 1); var caret = String(s.type);"
                         " s.selectAllChildren(el('a')); var range = String(s.type);"
                         " return none + ' ' + caret + ' ' + range;"),
    ("range-at", "var s = st(); s.selectAllChildren(el('r')); var r = s.getRangeAt(0);"
                 " return r.startContainer.nodeName + ' ' + r.startOffset + ' '"
                 " + r.endContainer.nodeName + ' ' + r.endOffset;"),
    ("range-at-identity", "var s = st(); s.selectAllChildren(el('a'));"
                          " return String(s.getRangeAt(0) === s.getRangeAt(0));"),
    ("range-tracks", "var s = st(); s.selectAllChildren(el('a'));"
                     " s.getRangeAt(0).collapse(true);"
                     " return String(s.isCollapsed) + ' ' + s.anchorOffset;"),
    ("remove-all", "var s = st(); s.selectAllChildren(el('r')); s.removeAllRanges();"
                   " return s.rangeCount + ' ' + String(s.type) + ' '"
                   " + String(s.isCollapsed);"),
    ("remove-range", "var s = st(); s.selectAllChildren(el('r'));"
                     " s.removeRange(s.getRangeAt(0));"
                     " return String(s.rangeCount) + ' ' + String(s.type);"),
    ("add-range-twice", "var s = st(); var r = document.createRange();"
                        " r.selectNodeContents(el('a')); s.addRange(r); s.addRange(r);"
                        " return String(s.rangeCount) + ' '"
                        " + String(s.getRangeAt(0) === r);"),
    ("contains-node", "var s = st(); s.selectAllChildren(el('a'));"
                      " return [String(s.containsNode(el('a'), false)),"
                      " String(s.containsNode(el('b'), false)),"
                      " String(s.containsNode(el('a').firstChild, false))].join(',');"),
    ("tags", "return Object.prototype.toString.call(getSelection());"),
    # -- the interface itself: which of its methods exist is a question the two
    # -- references answer the same way, and one this engine answers differently
    ("typeof-extend", "return typeof getSelection().extend;"),
    ("methods", "var s = getSelection(); return ['collapse', 'collapseToStart',"
                " 'collapseToEnd', 'extend', 'setBaseAndExtent', 'selectAllChildren',"
                " 'addRange', 'removeRange', 'removeAllRanges', 'getRangeAt',"
                " 'containsNode', 'deleteFromDocument', 'empty'].map(function (k) {"
                " return k + ':' + (typeof s[k]); }).join(' ');"),
]

MUTATIONS: list[tuple[str, str]] = [
    ("delete-inside", "var s = st(); s.setBaseAndExtent(el('m0').firstChild, 1,"
                      " el('m0').firstChild, 4); s.deleteFromDocument();"
                      " return JSON.stringify(el('m0').textContent) + ' '"
                      " + String(s.isCollapsed) + ' ' + s.anchorOffset;"),
    ("delete-all", "var s = st(); s.selectAllChildren(el('m1')); s.deleteFromDocument();"
                   " return JSON.stringify(el('m1').textContent) + ' '"
                   " + String(s.rangeCount) + ' ' + String(s.type);"),
]

ERRORS: list[tuple[str, str]] = [
    ("get-range-past-end", "var s = st(); s.getRangeAt(5); return 'ok';"),
    ("collapse-offset", "var s = st(); s.collapse(el('b').firstChild, 99); return 'ok';"),
    ("base-offset", "var s = st(); s.setBaseAndExtent(el('a').firstChild, 9,"
                    " el('b').firstChild, 1); return 'ok';"),
    ("extend-offset", "var s = st(); s.collapse(el('a').firstChild, 1);"
                      " s.extend(el('b').firstChild, 9); return 'ok';"),
    ("two-ranges", "var s = st(); var r1 = document.createRange();"
                   " r1.selectNodeContents(el('a')); var r2 = document.createRange();"
                   " r2.selectNodeContents(el('b')); s.addRange(r1); s.addRange(r2);"
                   " return 'ok';"),
    ("node-shrunk-under-anchor", "var s = st(); s.collapse(el('m1').firstChild, 4);"
                                 " el('m1').firstChild.deleteData(0, 2);"
                                 " return String(s.anchorOffset);"),
]


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for shape in SHAPES:
        entries.append({"group": shape["group"], "kind": "shape", "text": shape["text"]})
    for name, _ in READS:
        entries.append({"group": "read", "kind": "read", "text": name})
    for name, _ in MUTATIONS:
        entries.append({"group": "mutation", "kind": "mutation", "text": name})
    for name, _ in ERRORS:
        entries.append({"group": "error", "kind": "error", "text": name})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    rng = random.Random(f"selection:{seed}:{index}")
    shape = rng.choice(SHAPES)
    wanted = size or rng.randint(9, 13)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('sel:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["sel", f"read:{name}"])
        decl[f"sel:read:{name}"] = f"shape {shape['group']!r}: {name}"
    name, body = mutation
    lines.append(f"OUT('sel:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["sel", f"mut:{name}"])
    decl[f"sel:mut:{name}"] = f"shape {shape['group']!r}: {name}"
    for name, body in ERRORS:
        lines.append(f"OUT('sel:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["sel", f"err:{name}"])
        decl[f"sel:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>selection case</title></head><body>"
            f'<div id="r">{shape["text"]}</div>{HOSTS}' + CANARY_HTML + "</body></html>")

    # The mutation control's page: one text node's content changed, on the page the
    # engine alone reads. `>one<` is on the page twice (`a` and the start of `c`), so
    # the first occurrence is changed and the control asks only what that moves.
    perturb = None
    if ">one<" in html and f"<p id=\"a\">one</p>".replace("<p", "<p") in html:
        perturb = {"field": "html", "old": '<p id="a">one</p>', "new": '<p id="a">ONE</p>',
                   "asks": [[element, key] for element, key in asks
                            if element == "sel" and key.startswith("read:")
                            and "empty-state" not in key and "same-object" not in key]}

    return {"name": f"case-{index:04d}", "html": html, "code": "\n".join(lines) + "\n",
            "asks": asks, "decl": decl, "perturb": perturb, "shape": shape["group"]}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the selection differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="read questions per case")
    parser.add_argument("--case", type=int, default=0)
    parser.add_argument("--vocabulary", action="store_true")
    args = parser.parse_args(argv)
    if args.vocabulary:
        entries = vocabulary()
        groups: dict[str, int] = {}
        for entry in entries:
            groups[entry["group"]] = groups.get(entry["group"], 0) + 1
        print(f"{len(entries)} entries: " + ", ".join(f"{n} {c}" for n, c in groups.items()))
        for entry in entries:
            print(f"  {entry['kind']:8s} {entry['group']:14s} {entry['text']!r}")
        return 0
    cases = make_cases(args.count, args.seed, args.size)
    if args.case:
        case = cases[args.case - 1]
        print(case["html"])
        print(case["code"])
        print(f"{len(case['asks'])} answers; shape {case['shape']}")
        return 0
    shapes: dict[str, int] = {}
    for case in cases:
        shapes[case["shape"]] = shapes.get(case["shape"], 0) + 1
    print(f"{len(cases)} cases, {sum(len(c['asks']) for c in cases)} answers, "
          f"{len(shapes)} shapes: " + ", ".join(f"{k} {v}" for k, v in shapes.items()))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
