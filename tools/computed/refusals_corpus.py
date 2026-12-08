"""The refusals differential's cases: when a DOM call throws, and with what.

Ten lanes have found defects in the *strictness of a refusal* — a rule inserted
where it should be refused, an `Attr` moved across a boundary — and every one of
them said the same thing about where a lane should look next. This is that lane.

A refusal is three facts, and a page can branch on each: the **name** of the
`DOMException` (`NotFoundError`, `HierarchyRequestError`, `SyntaxError`,
`InvalidCharacterError`, `NamespaceError`, `NotSupportedError`,
`InUseAttributeError`, `IndexSizeError`), whether it *is* a `DOMException` at all
(a `TypeError` is not, and a page that catches one kind and not the other behaves
differently), and its legacy **code** (8, 3, 12, 5, 14, 9, 10, 1). The corpus asks
all three of every refusal, plus the calls that are *silent* where a neighbour
throws — `insertBefore(node, null)`, `append(null)`, `getElementsByTagName('')` —
because an implementation that refuses too much is as wrong as one that refuses
too little.

Every question builds the nodes it needs, so no question shares state with
another, and every question is wrapped so a throw becomes an answer.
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

#: `SPACE` is the one string a question may hand to a parser or an attribute setter
#: to be refused; the mutation control rewrites it to something legal and every
#: question that uses it must move.
HELPERS = (
    "var SPACE = 'a b';",
    "function attempt(f) { try { var v = f(); return 'ok:' + String(v); }"
    " catch (x) { return x.name + '/' + String(x instanceof DOMException) + '/'"
    " + String(x.code); } }",
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
    "function el(i) { return document.getElementById(i); }",
)

READS: list[tuple[str, str]] = [
    # -- a node that is not there
    ("remove-not-child", "var a = document.createElement('div'),"
                         " b = document.createElement('div');"
                         " return attempt(function () { a.removeChild(b); });"),
    ("insert-before-not-child", "var a = document.createElement('div'),"
                                " b = document.createElement('i'),"
                                " c = document.createElement('b');"
                                " return attempt(function () { a.insertBefore(b, c); });"),
    ("replace-not-child", "var a = document.createElement('div'),"
                          " b = document.createElement('i'),"
                          " c = document.createElement('b');"
                          " return attempt(function () { a.replaceChild(b, c); });"),
    ("insert-before-self", "var a = document.createElement('div'),"
                           " b = document.createElement('i'); a.appendChild(b);"
                           " return attempt(function () { a.insertBefore(b, b); })"
                           " + ' ' + a.childNodes.length;"),
    # -- a tree that cannot hold what it is given
    ("cycle", "var a = document.createElement('div'), b = document.createElement('i');"
              " a.appendChild(b);"
              " return attempt(function () { b.appendChild(a); });"),
    ("append-self", "var a = document.createElement('div');"
                    " return attempt(function () { a.appendChild(a); });"),
    ("append-document", "var a = document.createElement('div');"
                        " return attempt(function () { a.appendChild(document); });"),
    ("append-text-to-document", "return attempt(function () {"
                                " document.appendChild(document.createElement('p')); });"),
    # -- an attribute or a name that is not one
    ("attr-space", "var a = document.createElement('div');"
                   " return attempt(function () { a.setAttribute(SPACE, 'v'); });"),
    ("attr-empty", "var a = document.createElement('div');"
                   " return attempt(function () { a.setAttribute('', 'v'); });"),
    ("attr-ns-prefix", "var a = document.createElement('div');"
                       " return attempt(function () {"
                       " a.setAttributeNS(null, 'p:q', 'v'); });"),
    ("create-element-space", "return attempt(function () {"
                             " document.createElement(SPACE); });"),
    ("create-element-angle", "return attempt(function () {"
                             " document.createElement('<x>'); });"),
    ("create-element-empty", "return attempt(function () {"
                             " document.createElement(''); });"),
    ("create-attribute-space", "return attempt(function () {"
                               " document.createAttribute(SPACE); });"),
    # -- a selector that does not parse
    ("qsa-syntax", "return attempt(function () { document.querySelectorAll('!!'); });"),
    ("qs-syntax", "return attempt(function () { document.querySelector('[a=]'); });"),
    ("matches-paren", "return attempt(function () {"
                      " document.createElement('div').matches('['); });"),
    ("closest-empty", "return attempt(function () {"
                      " document.createElement('div').closest(''); });"),
    ("adjacent-bad-position", "var a = document.createElement('div');"
                              " return attempt(function () {"
                              " a.insertAdjacentHTML('bad', '<i></i>'); });"),
    ("adjacent-element-bad", "var a = document.createElement('div');"
                             " return attempt(function () {"
                             " a.insertAdjacentElement('bad',"
                             " document.createElement('i')); });"),
    # -- a shadow root, and the attribute map
    ("attach-shadow-twice", "var a = document.createElement('div');"
                            " a.attachShadow({ mode: 'open' });"
                            " return attempt(function () {"
                            " a.attachShadow({ mode: 'open' }); });"),
    ("attach-shadow-bad-mode", "var a = document.createElement('div');"
                               " return attempt(function () {"
                               " a.attachShadow({ mode: 'nope' }); });"),
    ("attach-shadow-no-argument", "var a = document.createElement('div');"
                                  " return attempt(function () { a.attachShadow(); });"),
    ("attach-shadow-on-button", "var a = document.createElement('button');"
                                " return attempt(function () {"
                                " a.attachShadow({ mode: 'open' }); });"),
    ("in-use-attribute", "var a = document.createElement('div'),"
                         " b = document.createElement('div');"
                         " a.setAttribute('k', '1');"
                         " return attempt(function () {"
                         " b.setAttributeNode(a.getAttributeNode('k')); });"),
    ("remove-named-item-missing", "var a = document.createElement('div');"
                                  " return attempt(function () {"
                                  " a.attributes.removeNamedItem('nope'); });"),
    # -- text, documents and the exception itself
    ("split-text-past-end", "var t = document.createTextNode('ab');"
                            " return attempt(function () { t.splitText(99); });"),
    ("split-text-negative", "var t = document.createTextNode('ab');"
                            " return attempt(function () { t.splitText(-1); });"),
    ("clone-document", "return attempt(function () {"
                       " return document.cloneNode(true).nodeType; });"),
    ("import-document", "return attempt(function () {"
                        " document.importNode(document, true); });"),
    ("dom-exception-shape", "var e = new DOMException('m', 'SyntaxError');"
                            " return [e.name, e.message, String(e.code),"
                            " String(e instanceof DOMException),"
                            " Object.prototype.toString.call(e)].join(',');"),
    ("dom-exception-default", "var e = new DOMException('m');"
                              " return e.name + '/' + e.code + '/' + e.message;"),
    ("code-constants", "return [DOMException.NOT_FOUND_ERR,"
                       " DOMException.HIERARCHY_REQUEST_ERR, DOMException.SYNTAX_ERR,"
                       " DOMException.INDEX_SIZE_ERR, DOMException.INVALID_CHARACTER_ERR,"
                       " DOMException.NOT_SUPPORTED_ERR, DOMException.NAMESPACE_ERR].join(',');"),
]

MUTATIONS: list[tuple[str, str]] = [
    ("silent-where-neighbour-throws", "var a = document.createElement('div'),"
                                      " b = document.createElement('i');"
                                      " return attempt(function () {"
                                      " a.insertBefore(b, null); }) + ' ' + a.childNodes.length;"),
    ("append-coerces-its-arguments", "var a = document.createElement('div');"
                                     " a.append('x', 1, null, undefined);"
                                     " return a.childNodes.length + ' ' + a.textContent;"),
]

ERRORS: list[tuple[str, str]] = [
    ("get-elements-by-empty-name", "var a = document.createElement('div');"
                                   " return String(a.getElementsByTagName('').length) + ' '"
                                   " + String(a.getElementsByClassName('').length);"),
    ("remove-attribute-missing", "var a = document.createElement('div');"
                                 " a.removeAttribute('nope');"
                                 " return String(a.attributes.length);"),
    ("dispatch-not-an-event", "var a = document.createElement('div');"
                              " return attempt(function () { a.dispatchEvent({}); });"),
    ("add-listener-not-a-function", "var a = document.createElement('div');"
                                    " return attempt(function () {"
                                    " a.addEventListener('x', 5); });"),
    ("observe-nothing", "return attempt(function () {"
                        " new MutationObserver(function () {}).observe("
                        "document.createElement('div'), {}); });"),
    ("range-start-past-end", "var t = document.createTextNode('ab');"
                             " var r = document.createRange();"
                             " return attempt(function () { r.setStart(t, 99); });"),
]


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for name, _ in READS:
        entries.append({"group": "read", "kind": "read", "text": name})
    for name, _ in MUTATIONS:
        entries.append({"group": "mutation", "kind": "mutation", "text": name})
    for name, _ in ERRORS:
        entries.append({"group": "error", "kind": "error", "text": name})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    rng = random.Random(f"refusals:{seed}:{index}")
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('rf:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["rf", f"read:{name}"])
        decl[f"rf:read:{name}"] = name
    name, body = mutation
    lines.append(f"OUT('rf:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["rf", f"mut:{name}"])
    decl[f"rf:mut:{name}"] = name
    for name, body in ERRORS:
        lines.append(f"OUT('rf:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["rf", f"err:{name}"])
        decl[f"rf:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>refusals case</title></head><body>"
            '<div id="h"></div>' + CANARY_HTML + "</body></html>")
    code = "\n".join(lines) + "\n"

    # The mutation control's move: the one string that is refused becomes a legal
    # one, so every question that hands it to a parser or an attribute setter must
    # answer `ok` where it answered `InvalidCharacterError`.
    perturb = None
    old, new = "var SPACE = 'a b';", "var SPACE = 'ab';"
    if code.count(old) == 1:
        perturb = {"field": "code", "old": old, "new": new,
                   "asks": [[element, key] for element, key in asks
                            if element == "rf"]}

    return {"name": f"case-{index:04d}", "html": html, "code": code,
            "asks": asks, "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the refusals differential's cases")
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
        print(f"{len(case['asks'])} answers")
        return 0
    print(f"{len(cases)} cases, {sum(len(c['asks']) for c in cases)} answers")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
