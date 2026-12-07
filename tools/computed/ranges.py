"""The Range differential's cases: two boundary points on a tree, named three ways.

One case is a page with a small tree and four identical `<div>` hosts, and a
programme of range questions: each question builds a `Range` of its own, does one
thing with it, and answers with a string. Nothing is shared between questions, so
the order they run in never carries meaning — which is the rule the declaration
lanes run on, one object model over.

A question that throws answers with the error's name (`!InvalidStateError`), so a
range operation the two references refuse is a question the lane can still grade:
thirty questions in a row cannot be lost to the first one that throws.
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

#: The programme's helpers. `safe` is what makes a throw an answer rather than a
#: dead case; the rest name the tree once.
HELPERS = (
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
    "function el(i) { return document.getElementById(i); }",
    "function R() { return document.createRange(); }",
    "function spot(r) { return r.startContainer.nodeName + '@' + r.startOffset"
    " + '-' + r.endContainer.nodeName + '@' + r.endOffset; }",
)

# The four trees. Every shape has `a`, `b` and `r`, so a question about any of
# them is a question in every case; what changes is what the boundary points are
# made of — a text node, an element, a comment between them, an element whose
# first child is an element.
SHAPES = [
    {"group": "flat", "text": '<p id="a">one</p><p id="b">two</p>'},
    {"group": "text-between", "text": '<p id="a">one</p>middle<p id="b">two</p>'},
    {"group": "comment-between", "text": '<div id="a">one</div><!--c--><div id="b">two</div>'},
    {"group": "nested", "text": '<p id="a"><i>one</i></p><p id="b">two</p>'},
]

#: The hosts a mutating question is free to rewrite; each is used by one question
#: and every one starts the same way, so a mutation cannot be read by another.
HOSTS = ('<div id="m0">alpha</div><div id="m1">alpha</div>'
         '<div id="m2">alpha</div><div id="m3"><i>alpha</i>beta<i>gamma</i></div>'
         '<table><tbody><tr><td id="t0">cell</td></tr></tbody></table>'
         '<div id="x0"><b>detached</b> tail</div>')

# Read-only questions: each returns a string from a `Range` of its own.
READS: list[tuple[str, str]] = [
    ("text", "var r = R(); r.setStart(el('a').firstChild, 1);"
             " r.setEnd(el('b').firstChild, 2); return r.toString();"),
    ("tree", "var r = R(); r.selectNodeContents(el('r')); return r.toString();"),
    ("collapsed", "var r = R(); r.setStart(el('a').firstChild, 1);"
                  " r.setEnd(el('a').firstChild, 1); return String(r.collapsed);"),
    ("not-collapsed", "var r = R(); r.setStart(el('a').firstChild, 1);"
                      " r.setEnd(el('b').firstChild, 2); return String(r.collapsed);"),
    ("start", "var r = R(); r.setStart(el('a').firstChild, 1);"
              " return spot(r).split('-')[0];"),
    ("end", "var r = R(); r.setEnd(el('b').firstChild, 2); return spot(r).split('-')[1];"),
    ("span", "var r = R(); r.setStart(el('a').firstChild, 1);"
             " r.setEnd(el('b').firstChild, 1); return spot(r);"),
    ("common-ancestor", "var r = R(); r.setStart(el('a').firstChild, 1);"
                        " r.setEnd(el('b').firstChild, 1);"
                        " return r.commonAncestorContainer.nodeName + '#'"
                        " + (r.commonAncestorContainer.id || '-');"),
    ("clone-count", "var r = R(); r.setStart(el('a').firstChild, 1);"
                    " r.setEnd(el('b').firstChild, 2); var f = r.cloneContents();"
                    " return f.childNodes.length + ' ' + f.textContent;"),
    ("clone-shape", "var r = R(); r.selectNodeContents(el('r')); var f = r.cloneContents();"
                    " return f.childNodes.length + ' ' + f.firstChild.nodeName + ' '"
                    " + f.lastChild.nodeName;"),
    ("select-node", "var r = R(); r.selectNode(el('b'));"
                    " return r.toString() + '|' + r.startOffset + ',' + r.endOffset;"),
    ("select-contents", "var r = R(); r.selectNodeContents(el('b')); return spot(r);"),
    ("collapse-start", "var r = R(); r.selectNodeContents(el('a')); r.collapse(true);"
                       " return String(r.collapsed) + ' ' + spot(r);"),
    ("collapse-end", "var r = R(); r.selectNodeContents(el('a')); r.collapse(false);"
                     " return String(r.collapsed) + ' ' + spot(r);"),
    ("set-start-after", "var r = R(); r.setStartAfter(el('a')); r.setEnd(el('b'), 1);"
                        " return spot(r);"),
    ("set-start-before", "var r = R(); r.setStartBefore(el('a'));"
                         " r.setEnd(el('b'), 0); return spot(r);"),
    ("set-end-before", "var r = R(); r.setStart(el('a'), 0); r.setEndBefore(el('b'));"
                       " return spot(r);"),
    ("set-end-after", "var r = R(); r.setStart(el('a'), 0); r.setEndAfter(el('b'));"
                      " return spot(r);"),
    ("backwards", "var r = R(); r.setStart(el('b').firstChild, 1);"
                  " r.setEnd(el('a').firstChild, 1);"
                  " return String(r.collapsed) + ' ' + r.toString();"),
    ("cmp-start-to-start", "var a = R(); a.setStart(el('a').firstChild, 1);"
                           " var b = R(); b.setStart(el('a').firstChild, 2);"
                           " return String(a.compareBoundaryPoints(Range.START_TO_START, b));"),
    ("cmp-end-to-end", "var a = R(); a.setEnd(el('b').firstChild, 1);"
                       " var b = R(); b.setEnd(el('b').firstChild, 2);"
                       " return String(a.compareBoundaryPoints(Range.END_TO_END, b));"),
    ("cmp-start-to-end", "var a = R(); a.setStart(el('a').firstChild, 1);"
                         " var b = R(); b.setEnd(el('b').firstChild, 1);"
                         " return String(a.compareBoundaryPoints(Range.START_TO_END, b));"),
    ("cmp-end-to-start", "var a = R(); a.setEnd(el('b').firstChild, 1);"
                         " var b = R(); b.setStart(el('a').firstChild, 1);"
                         " return String(a.compareBoundaryPoints(Range.END_TO_START, b));"),
    ("compare-point", "var r = R(); r.setStart(el('a').firstChild, 1);"
                      " r.setEnd(el('a').firstChild, 2);"
                      " return [r.comparePoint(el('a').firstChild, 0),"
                      " r.comparePoint(el('a').firstChild, 1),"
                      " r.comparePoint(el('a').firstChild, 3)].join(',');"),
    ("is-point-in", "var r = R(); r.setStart(el('a').firstChild, 1);"
                    " r.setEnd(el('a').firstChild, 2);"
                    " return [r.isPointInRange(el('a').firstChild, 0),"
                    " r.isPointInRange(el('a').firstChild, 1),"
                    " r.isPointInRange(el('a').firstChild, 3)].join(',');"),
    ("intersects", "var r = R(); r.setStart(el('a').firstChild, 1);"
                   " r.setEnd(el('a').firstChild, 2);"
                   " return [r.intersectsNode(el('a')), r.intersectsNode(el('b')),"
                   " r.intersectsNode(el('a').firstChild)].join(',');"),
    ("constructor", "var r = new Range(); r.selectNodeContents(el('a'));"
                    " return r.toString() + ' ' + spot(r);"),
    ("detach", "var r = R(); r.detach(); return String(r.collapsed);"),
    ("contextual-count", "var r = R(); r.selectNodeContents(el('a'));"
                         " return String(r.createContextualFragment('<b>x</b>y').childNodes.length);"),
    ("contextual-text", "var r = R(); r.selectNodeContents(el('a'));"
                        " return r.createContextualFragment('<b>x</b>y').textContent;"),
    ("static-constants", "return [Range.START_TO_START, Range.START_TO_END,"
                         " Range.END_TO_START, Range.END_TO_END].join(',');"),
    # -- a copy of a range is a range: the two do not move together
    ("clone-range", "var a = R(); a.setStart(el('a').firstChild, 1);"
                    " a.setEnd(el('b').firstChild, 1); var b = a.cloneRange();"
                    " b.collapse(true); return spot(a) + ' | ' + spot(b);"),
    ("clone-range-text", "var a = R(); a.selectNodeContents(el('r'));"
                         " var b = a.cloneRange(); return b.toString() + ' '"
                         " + String(b === a);"),
    # -- the fragment a context-sensitive parse builds in a cell
    ("contextual-cell", "var r = R(); r.selectNodeContents(el('t0'));"
                        " return r.createContextualFragment('<tr><td>y</td></tr>').textContent;"),
    ("contextual-cell-count", "var r = R(); r.selectNodeContents(el('t0'));"
                              " return String(r.createContextualFragment("
                              "'<tr><td>y</td></tr>').childNodes.length);"),
    # -- an `Attr` is a node a range's boundary may be in (DOM §5.2.2 refuses only
    # -- a doctype, and validates the offset against the node's own children)
    ("attr-boundary", "var r = R(); r.setStart(el('a').attributes.getNamedItem('id'), 0);"
                      " return spot(r) + ' ' + String(r.collapsed) + ' '"
                      " + String(r.startContainer.nodeType);"),
    ("attr-to-text", "var r = R(); r.setStart(el('a').attributes.getNamedItem('id'), 0);"
                     " r.setEnd(el('b').firstChild, 1); return r.toString() + ' ' + spot(r);"),
    ("attr-common", "var r = R(); r.setStart(el('a').attributes.getNamedItem('id'), 0);"
                    " r.setEnd(el('b'), 1);"
                    " return r.commonAncestorContainer.nodeName + '#'"
                    " + (r.commonAncestorContainer.id || '-');"),
    # -- a range whose ends are of different kinds
    ("mixed-ends", "var r = R(); r.setStart(el('a'), 0);"
                   " r.setEnd(el('b').firstChild, 2); return r.toString() + ' ' + spot(r);"),
    # -- detached Nodes still have roots and tree order for their own ranges
    ("detached-tree-order", "var n = el('x0').cloneNode(true); var r = R();"
                             " r.setStart(n.firstChild.firstChild, 2); r.setEnd(n, 1);"
                             " return r.toString() + ' ' + spot(r) + ' '"
                             " + r.commonAncestorContainer.nodeName;"),
    ("different-detached-roots", "var a = el('x0').cloneNode(true), b = el('x0').cloneNode(true);"
                                  " var r = R(); r.setStart(a.firstChild.firstChild, 2);"
                                  " r.setEnd(b.firstChild.firstChild, 3);"
                                  " return String(r.collapsed) + ' ' + spot(r) + ' ' + r.toString();"),
    ("detached-intersects", "var n = el('x0').cloneNode(true);"
                            " var r = R(); r.selectNodeContents(el('r'));"
                            " return String(r.intersectsNode(n));"),
    ("normalize-then-read", "el('x0').appendChild(document.createElement('i'));"
                            " el('x0').normalize(); var r = R();"
                            " r.selectNodeContents(el('x0')); return r.toString();"),
    ("tree-string-element-ends", "var r = R(); r.setStart(el('r'), 1);"
                                 " r.setEnd(el('r'), 2); return r.toString();"),
]

#: Mutating questions: each rewrites its own host, so the page is never read twice
#: by two of them.
MUTATIONS: list[tuple[str, str]] = [
    ("surround", "var r = R(); r.selectNodeContents(el('m0').firstChild);"
                 " r.surroundContents(document.createElement('i'));"
                 " return el('m0').innerHTML;"),
    ("surround-partial", "var r = R(); r.setStart(el('m3').firstChild.firstChild, 1);"
                         " r.setEnd(el('m3').childNodes[2].firstChild, 1);"
                         " return safe(function () {"
                         " r.surroundContents(document.createElement('b')); return 'ok'; });"),
    ("extract", "var r = R(); r.setStart(el('m1').firstChild, 1);"
                " r.setEnd(el('m1').firstChild, 3);"
                " return r.extractContents().textContent + ' ' + el('m1').textContent;"),
    ("delete", "var r = R(); r.setStart(el('m2').firstChild, 1);"
               " r.setEnd(el('m2').firstChild, 4); r.deleteContents();"
               " return el('m2').textContent + '|' + String(r.collapsed) + ' ' + spot(r);"),
    ("insert", "var r = R(); r.setStart(el('m2').firstChild, 2);"
               " r.insertNode(document.createElement('b')); return el('m2').innerHTML;"),
    # -- `insertNode` splits the text and moves both ends with it
    ("insert-moves", "var r = R(); r.setStart(el('m1').firstChild, 2);"
                     " r.setEnd(el('m1').firstChild, 4);"
                     " r.insertNode(document.createElement('b'));"
                     " return spot(r) + ' ' + el('m1').innerHTML;"),
    # -- an extraction whose fragment is not the whole of the tree
    ("extract-shape", "var r = R(); r.setStart(el('m3').firstChild.firstChild, 1);"
                      " r.setEnd(el('m3').childNodes[2].firstChild, 3);"
                      " var f = r.extractContents();"
                      " return f.childNodes.length + ' ' + f.nodeName + ' '"
                      " + el('m3').innerHTML;"),
]

#: Questions about what a range refuses. Each is its own `safe`, so the name of the
#: error is the answer and the three implementations can be compared on it.
ERRORS: list[tuple[str, str]] = [
    ("set-start-past-end", "var r = R(); r.setStart(el('a'), 99); return 'ok';"),
    ("set-start-document", "var r = R(); r.setStart(document, 0); return 'ok';"),
    ("set-start-negative", "var r = R(); r.setStart(el('a').firstChild, -1); return 'ok';"),
    ("compare-bad-mode", "var r = R(); r.compareBoundaryPoints(99, R()); return 'ok';"),
    ("compare-point-doc", "var r = R(); r.comparePoint(document, 0); return 'ok';"),
    ("set-end-doctype", "var r = R(); r.setEnd(el('a'), 99); return 'ok';"),
    ("set-start-on-doctype", "var r = R(); r.setStart(document.doctype, 0); return 'ok';"),
    ("set-start-on-attribute", "var r = R();"
                               " r.setStart(el('a').attributes.getNamedItem('id'), 0);"
                               " return 'ok';"),
    ("set-end-on-attribute", "var r = R();"
                             " r.setEnd(el('a').attributes.getNamedItem('id'), 0);"
                             " return 'ok';"),
    ("set-end-past-attribute", "var r = R();"
                               " r.setEnd(el('a').attributes.getNamedItem('id'), 1);"
                               " return 'ok';"),
    ("select-detached", "var r = R(); r.selectNode(el('x0').cloneNode(true)); return 'ok';"),
]


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for shape in SHAPES:
        entries.append({"group": shape["group"], "kind": "shape", "text": shape["text"]})
    for name, body in READS:
        entries.append({"group": "read", "kind": "read", "text": name})
    for name, body in MUTATIONS:
        entries.append({"group": "mutation", "kind": "mutation", "text": name})
    for name, body in ERRORS:
        entries.append({"group": "error", "kind": "error", "text": name})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    """One tree, a programme of range questions, and the answers it prints."""
    rng = random.Random(f"range:{seed}:{index}")
    shape = rng.choice(SHAPES)
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)
    errors = list(ERRORS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('range:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["range", f"read:{name}"])
        decl[f"range:read:{name}"] = f"shape {shape['group']!r}: {name}"
    name, body = mutation
    lines.append(f"OUT('range:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["range", f"mut:{name}"])
    decl[f"range:mut:{name}"] = f"shape {shape['group']!r}: {name}"
    for name, body in errors:
        lines.append(f"OUT('range:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["range", f"err:{name}"])
        decl[f"range:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>range case</title></head><body>"
            f'<div id="r">{shape["text"]}</div>{HOSTS}' + CANARY_HTML + "</body></html>")

    # The mutation control's page: one text node's content changed, on the page the
    # engine alone reads. `>one<` is on the page once and is inside the tree the
    # read questions take their boundary points from, so a move is visible in them
    # and in the answers that quote the text, and nothing else.
    perturb = None
    if html.count(">one<") == 1:
        perturb = {"field": "html", "old": ">one<", "new": ">ONE<",
                   "asks": [[element, key] for element, key in asks
                            if element == "range" and key.startswith("read:")]}

    return {"name": f"case-{index:04d}", "html": html, "code": "\n".join(lines) + "\n",
            "asks": asks, "decl": decl, "perturb": perturb, "shape": shape["group"]}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the Range differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="read questions per case (0: ten to fourteen)")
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
            print(f"  {entry['kind']:8s} {entry['group']:16s} {entry['text']!r}")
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
          f"{len(shapes)} shapes used: " + ", ".join(f"{k} {v}" for k, v in shapes.items()))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
