"""The walker differential's cases: a walk of a tree, a `TreeWalker` and a `NodeIterator`.

One case is a page with a small tree, two hosts a mutating walk is free to
rewrite, and a programme of walker questions. Each question builds its own walker
or iterator, does one thing with it, and answers with a string, so the order the
questions run in never carries meaning; each is wrapped, so a walker that throws
answers with the error's name instead of taking the rest of the case with it.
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
    "function name(n) { return n ? n.nodeName + (n.id || '') : 'null'; }",
    "function names(list) { var out = []; for (var i = 0; i < list.length; i++)"
    " out.push(name(list[i])); return out.join(','); }",
    "function text(n) { return n.nodeType === 3 ? JSON.stringify(n.data) : '#' + n.nodeName; }",
    "function texts(list) { var out = []; for (var i = 0; i < list.length; i++)"
    " out.push(list[i].nodeType === 3 ? JSON.stringify(list[i].data)"
    " : list[i].nodeName); return out.join(','); }",
)

#: The trees. Every shape has `root` and an `a` and a `b` inside it, so a question
#: that names them is a question in every case; what changes is what is between
#: them — text nodes, a comment, an element with an id of its own.
SHAPES = [
    {"group": "flat", "text": '<p id="a">one</p><span id="b">two<b>x</b></span><!--k-->'},
    {"group": "comment-first", "text": '<!--k--><p id="a">one</p><p id="b">two</p>'},
    {"group": "text-between", "text": '<p id="a">one</p>middle<span id="b">two</span>'},
    {"group": "nested", "text": '<div id="a"><i>one</i></div><div id="b"><i>two</i></div>'},
]

#: Hosts for the walks that change the tree while they walk it.
HOSTS = ('<div id="m0"><i id="m0a">a</i><i id="m0b">b</i><i id="m0c">c</i></div>'
         '<div id="m1"><i id="m1a">a</i><i id="m1b">b</i></div>')

READS: list[tuple[str, str]] = [
    ("tw-root", "var w = document.createTreeWalker(el('root'));"
                " return w.root.id + ' ' + w.whatToShow + ' ' + w.currentNode.nodeName;"),
    ("tw-next-all", "var w = document.createTreeWalker(el('root')); var out = [];"
                    " while (w.nextNode()) out.push(w.currentNode); return names(out);"),
    ("tw-next-text", "var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_TEXT);"
                     " var out = []; while (w.nextNode()) out.push(w.currentNode);"
                     " return texts(out);"),
    ("tw-next-comment", "var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_COMMENT);"
                        " var out = []; while (w.nextNode()) out.push(w.currentNode);"
                        " return names(out) + '|' + texts(out);"),
    ("tw-prev-all", "var w = document.createTreeWalker(el('root')); w.nextNode(); w.nextNode();"
                    " w.nextNode(); var out = []; while (w.previousNode())"
                    " out.push(w.currentNode); return names(out);"),
    ("tw-prev-start", "var w = document.createTreeWalker(el('root'));"
                      " return String(w.previousNode());"),
    ("tw-nav", "var w = document.createTreeWalker(el('root'));"
               " return names([w.firstChild(), w.nextSibling(), w.nextSibling(),"
               " w.parentNode()]);"),
    ("tw-last", "var w = document.createTreeWalker(el('root'));"
                " return names([w.lastChild(), w.previousSibling()]);"),
    ("tw-parent-from-root", "var w = document.createTreeWalker(el('root'));"
                            " return String(w.parentNode()) + ' ' + w.currentNode.id;"),
    ("tw-zero", "var w = document.createTreeWalker(el('root'), 0);"
                " return String(w.nextNode());"),
    ("tw-show-element", "var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT);"
                        " var out = []; while (w.nextNode()) out.push(w.currentNode);"
                        " return names(out);"),
    # -- the three answers a filter has, which are not the same answer in the two objects
    ("tw-skip", "var f = { acceptNode: function (n) { return n.id === 'a'"
                " ? NodeFilter.FILTER_SKIP : NodeFilter.FILTER_ACCEPT; } };"
                " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                " var out = []; while (w.nextNode()) out.push(w.currentNode); return names(out);"),
    ("tw-reject", "var f = { acceptNode: function (n) { return n.id === 'a'"
                  " ? NodeFilter.FILTER_REJECT : NodeFilter.FILTER_ACCEPT; } };"
                  " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                  " var out = []; while (w.nextNode()) out.push(w.currentNode); return names(out);"),
    ("tw-filter-fn", "var seen = 0; var f = function () { seen++;"
                     " return NodeFilter.FILTER_ACCEPT; };"
                     " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                     " while (w.nextNode()) {} return String(seen);"),
    ("tw-filter-null", "var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT,"
                       " null); var out = []; while (w.nextNode()) out.push(w.currentNode);"
                       " return names(out);"),
    ("tw-set-current", "var w = document.createTreeWalker(el('root'));"
                       " w.currentNode = el('a'); return names([w.currentNode, w.nextNode()]);"),
    ("tw-outside-current", "var w = document.createTreeWalker(el('root'));"
                           " w.currentNode = document.body; return String(w.nextNode()) + ' '"
                           " + w.currentNode.nodeName;"),
    ("tw-after-last", "var w = document.createTreeWalker(el('root'));"
                      " while (w.nextNode()) {} var last = w.currentNode;"
                      " return String(w.nextNode()) + ' ' + String(w.currentNode === last);"),
    ("tw-sibling-from-last", "var w = document.createTreeWalker(el('root'));"
                             " while (w.nextNode()) {} return String(w.nextSibling()) + ' '"
                             " + String(w.firstChild());"),
    ("ni-next-all", "var i = document.createNodeIterator(el('root')); var out = [];"
                    " while (i.nextNode()) out.push(i.referenceNode); return names(out);"),
    ("ni-prev-all", "var i = document.createNodeIterator(el('root')); i.nextNode();"
                    " i.nextNode(); i.nextNode(); var out = []; while (i.previousNode())"
                    " out.push(i.referenceNode); return names(out);"),
    ("ni-ref", "var i = document.createNodeIterator(el('root'));"
               " var first = name(i.referenceNode) + ' '"
               " + String(i.pointerBeforeReferenceNode); i.nextNode();"
               " return first + ' | ' + name(i.referenceNode) + ' '"
               " + String(i.pointerBeforeReferenceNode);"),
    ("ni-ref-back", "var i = document.createNodeIterator(el('root')); i.nextNode();"
                    " i.nextNode(); i.previousNode();"
                    " return name(i.referenceNode) + ' ' + String(i.pointerBeforeReferenceNode);"),
    ("ni-alternate", "var i = document.createNodeIterator(el('root'), NodeFilter.SHOW_ELEMENT);"
                     " var out = []; out.push(name(i.nextNode())); out.push(name(i.nextNode()));"
                     " out.push(name(i.previousNode())); out.push(name(i.nextNode()));"
                     " return out.join(',');"),
    ("ni-text", "var i = document.createNodeIterator(el('root'), NodeFilter.SHOW_TEXT);"
                " var out = []; while (i.nextNode()) out.push(i.referenceNode);"
                " return texts(out);"),
    # -- reject does not prune an iterator, because an iterator has nothing to prune
    ("ni-reject", "var f = { acceptNode: function (n) { return n.id === 'a'"
                  " ? NodeFilter.FILTER_REJECT : NodeFilter.FILTER_ACCEPT; } };"
                  " var i = document.createNodeIterator(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                  " var out = []; while (i.nextNode()) out.push(i.referenceNode);"
                  " return names(out);"),
    ("ni-detach", "var i = document.createNodeIterator(el('root')); i.detach();"
                  " return name(i.nextNode());"),
    ("ni-filter-throw", "var f = { acceptNode: function () { throw new RangeError('boom'); } };"
                        " var i = document.createNodeIterator(el('root'),"
                        " NodeFilter.SHOW_ELEMENT, f); return String(i.nextNode());"),
    ("constants", "return [NodeFilter.FILTER_ACCEPT, NodeFilter.FILTER_REJECT,"
                  " NodeFilter.FILTER_SKIP, NodeFilter.SHOW_ELEMENT, NodeFilter.SHOW_TEXT,"
                  " NodeFilter.SHOW_COMMENT, NodeFilter.SHOW_ALL].join(',');"),
    # -- filters whose answers are not 1, 2 or 3, and whatToShow values that are
    # -- not a bitmask anyone writes: the reference and the filter's return are both
    # -- coerced, and the coercion is where two implementations can differ
    ("filter-half", "var f = function () { return 1.5; };"
                    " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                    " return name(w.nextNode());"),
    ("filter-string", "var f = function () { return '1'; };"
                      " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                      " return name(w.nextNode());"),
    ("filter-true", "var f = function () { return true; };"
                    " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                    " return name(w.nextNode());"),
    ("filter-undefined", "var f = function () { return undefined; };"
                         " var w = document.createTreeWalker(el('root'), NodeFilter.SHOW_ELEMENT, f);"
                         " return name(w.nextNode());"),
    ("filter-fn-with-accept", "var f = function () { return 1; };"
                              " f.acceptNode = function () { return 2; };"
                              " var w = document.createTreeWalker(el('root'),"
                              " NodeFilter.SHOW_ELEMENT, f); return name(w.nextNode());"),
    ("filter-throws-number", "var w = document.createTreeWalker(el('root'),"
                             " NodeFilter.SHOW_ELEMENT,"
                             " { acceptNode: function () { throw 42; } });"
                             " var e = 'none'; try { w.nextNode(); } catch (x) {"
                             " e = typeof x + ' ' + String(x); } return e;"),
    ("show-negative", "var w = document.createTreeWalker(el('root'), -1);"
                      " var out = []; while (w.nextNode()) out.push(w.currentNode);"
                      " return String(w.whatToShow) + ' ' + names(out);"),
    ("show-beyond-32-bits", "var w = document.createTreeWalker(el('root'), 4294967296 + 1);"
                            " return String(w.whatToShow);"),
    ("show-undefined", "var w = document.createTreeWalker(el('root'), undefined);"
                       " return String(w.whatToShow) + ' ' + name(w.nextNode());"),
    ("document-root", "var w = document.createTreeWalker(document, NodeFilter.SHOW_ELEMENT);"
                      " var out = []; while (w.nextNode()) out.push(w.currentNode.nodeName);"
                      " return out.join(',');"),
    ("current-fragment", "var w = document.createTreeWalker(el('root'));"
                         " w.currentNode = document.createDocumentFragment();"
                         " return w.currentNode.nodeName + ' ' + String(w.nextNode());"),
    ("identity", "var w = document.createTreeWalker(el('root')); w.nextNode();"
                 " return String(w.currentNode === el('a'));"),
    ("pointer-sequence", "var i = document.createNodeIterator(el('root'),"
                         " NodeFilter.SHOW_ELEMENT); var out = [];"
                         " out.push(String(i.pointerBeforeReferenceNode)); i.nextNode();"
                         " out.push(String(i.pointerBeforeReferenceNode)); i.previousNode();"
                         " out.push(String(i.pointerBeforeReferenceNode)); i.previousNode();"
                         " out.push(String(i.pointerBeforeReferenceNode)); return out.join(',');"),
    ("iterator-filter-calls", "var seen = [];"
                              " var i = document.createNodeIterator(el('root'),"
                              " NodeFilter.SHOW_ELEMENT, { acceptNode: function (n) {"
                              " seen.push(n.nodeName); return NodeFilter.FILTER_ACCEPT; } });"
                              " i.nextNode(); return seen.join(',');"),
    ("iterator-root-rejected", "var i = document.createNodeIterator(el('root'),"
                               " NodeFilter.SHOW_ELEMENT, { acceptNode: function (n) {"
                               " return n.id === 'root' ? NodeFilter.FILTER_REJECT"
                               " : NodeFilter.FILTER_ACCEPT; } });"
                               " return String(i.nextNode());"),
    ("walker-root-rejected", "var w = document.createTreeWalker(el('root'),"
                             " NodeFilter.SHOW_ELEMENT, { acceptNode: function (n) {"
                             " return n.id === 'root' ? NodeFilter.FILTER_REJECT"
                             " : NodeFilter.FILTER_ACCEPT; } });"
                             " return String(w.nextNode());"),
    ("walker-filter-scope", "var root = el('root'); var outside = false;"
                            " var w = document.createTreeWalker(root,"
                            " NodeFilter.SHOW_ELEMENT, { acceptNode: function (n) {"
                            " for (var p = n; p; p = p.parentNode) {"
                            " if (p === root) return NodeFilter.FILTER_ACCEPT; }"
                            " outside = true; return NodeFilter.FILTER_ACCEPT; } });"
                            " while (w.nextNode()) {} return String(outside);"),
    ("detach-twice", "var i = document.createNodeIterator(el('root'),"
                     " NodeFilter.SHOW_ELEMENT); i.detach(); i.detach();"
                     " return name(i.nextNode());"),
    ("tags", "return Object.prototype.toString.call(document.createTreeWalker(el('root')))"
             " + ' ' + Object.prototype.toString.call(document.createNodeIterator(el('root')));"),
]

#: Questions that change the tree while they walk it: each has a host of its own.
MUTATIONS: list[tuple[str, str]] = [
    ("remove-ahead", "var host = el('m0'); var i = document.createNodeIterator(host,"
                     " NodeFilter.SHOW_ELEMENT); var out = []; out.push(name(i.nextNode()));"
                     " host.removeChild(el('m0b')); out.push(name(i.nextNode()));"
                     " out.push(name(i.nextNode())); return out.join(',') + ' | '"
                     " + names(host.querySelectorAll('i'));"),
    ("remove-behind", "var host = el('m1'); var i = document.createNodeIterator(host,"
                      " NodeFilter.SHOW_ELEMENT); i.nextNode(); i.nextNode();"
                      " host.removeChild(el('m1a')); return name(i.nextNode()) + ' '"
                      " + name(i.previousNode()) + ' ' + String(i.pointerBeforeReferenceNode);"),
    ("root-removed", "var w = document.createTreeWalker(el('m0a'),"
                     " NodeFilter.SHOW_ELEMENT); el('m0').removeChild(el('m0a'));"
                     " return String(w.nextNode()) + ' ' + w.currentNode.id;"),
    ("filter-removes", "var host = el('m1');"
                       " var w = document.createTreeWalker(host, NodeFilter.SHOW_ELEMENT,"
                       " { acceptNode: function (n) {"
                       " if (n.id === 'm1b') n.parentNode.removeChild(n);"
                       " return NodeFilter.FILTER_ACCEPT; } }); var out = [];"
                       " while (w.nextNode()) out.push(w.currentNode.id);"
                       " return out.join(',') + ' | ' + host.innerHTML;"),
    ("insert-ahead", "var host = el('m1'); var w = document.createTreeWalker(host,"
                     " NodeFilter.SHOW_ELEMENT); w.nextNode();"
                     " host.appendChild(document.createElement('em'));"
                     " return name(w.nextNode()) + ' ' + host.innerHTML;"),
]

#: What the two factories refuse, and what an assignment refuses.
ERRORS: list[tuple[str, str]] = [
    ("no-argument", "document.createTreeWalker(); return 'ok';"),
    ("filter-number", "document.createTreeWalker(el('root'), 1, 5); return 'ok';"),
    ("filter-object-no-accept", "document.createTreeWalker(el('root'), 1, {});"
                                " return 'ok';"),
    ("current-null", "var w = document.createTreeWalker(el('root'));"
                     " w.currentNode = null; return 'ok';"),
    ("current-text-ok", "var w = document.createTreeWalker(el('root'));"
                        " w.currentNode = el('root'); return String(w.currentNode.id);"),
    ("what-to-show-string", "var w = document.createTreeWalker(el('root'), '1');"
                            " return String(w.whatToShow);"),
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
    rng = random.Random(f"walker:{seed}:{index}")
    shape = rng.choice(SHAPES)
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('walk:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["walk", f"read:{name}"])
        decl[f"walk:read:{name}"] = f"shape {shape['group']!r}: {name}"
    name, body = mutation
    lines.append(f"OUT('walk:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["walk", f"mut:{name}"])
    decl[f"walk:mut:{name}"] = f"shape {shape['group']!r}: {name}"
    for name, body in ERRORS:
        lines.append(f"OUT('walk:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["walk", f"err:{name}"])
        decl[f"walk:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>walker case</title></head><body>"
            f'<div id="root">{shape["text"]}</div>{HOSTS}' + CANARY_HTML + "</body></html>")

    # The mutation control's page: the text node of `a` changed, on the page the
    # engine alone reads. `>one<` is on the page once in every shape and is inside
    # the tree the walks take in, so a walk that reads text moves and a walk that
    # names elements does not.
    perturb = None
    if html.count(">one<") == 1:
        perturb = {"field": "html", "old": ">one<", "new": ">ONE<",
                   "asks": [[element, key] for element, key in asks
                            if element == "walk" and key.startswith("read:")]}

    return {"name": f"case-{index:04d}", "html": html, "code": "\n".join(lines) + "\n",
            "asks": asks, "decl": decl, "perturb": perturb, "shape": shape["group"]}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the walker differential's cases")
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
