"""The collections differential's cases: the objects a tree hands out, not the tree.

One case is a page of ten identical hosts (each `class="a b"`, `data-x="1"`), a
small tree of paragraphs, a `<link rel>` and two canaries, and a programme of
questions about the objects those hand out: `classList` (a `DOMTokenList`),
`relList`, `attributes` (a `NamedNodeMap`), `dataset` (a `DOMStringMap`), the live
`HTMLCollection`s (`children`, `getElementsByClassName`, `getElementsByTagName`),
the live `childNodes` `NodeList` and the static one `querySelectorAll` returns.

Every question owns a host of its own, so nothing one question does is visible to
another — the rule the declaration lanes run on, one family of objects over. The
fixed toggleAttribute follow-ups use fresh detached elements after the seeded
questions. Every question is wrapped, so a throw is an answer.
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
)

#: Ten hosts, one per question, each starting from the same state: a token list of
#: two tokens and one data attribute. `t0` is also the tree's parent of the
#: paragraphs, so the live collections have something to go stale about.
HOSTS = "".join(f'<div id="t{n}" class="a b" data-x="1"></div>' for n in range(10))

TREE = '<p id="p1" class="a">one</p><p id="p2">two</p><span>three</span>'

READS: list[tuple[str, str]] = [
    # -- a DOMTokenList
    ("cl-value", "var l = el('t0').classList;"
                 " return l.value + ' ' + l.length + ' ' + el('t0').className;"),
    ("cl-item", "var l = el('t0').classList;"
                " return [String(l.item(0)), String(l.item(1)), String(l.item(5))].join(',');"),
    ("cl-contains", "var l = el('t0').classList;"
                    " return [String(l.contains('a')), String(l.contains('z')),"
                    " String(l.contains('A'))].join(',');"),
    ("cl-add", "var l = el('t1').classList; l.add('c'); l.add('d', 'e');"
               " return el('t1').className + ' ' + l.length;"),
    ("cl-add-dupe", "var l = el('t2').classList; l.add('a'); l.add('a');"
                    " return el('t2').className + ' ' + l.length;"),
    ("cl-remove", "var l = el('t3').classList; l.remove('a'); l.remove('zz');"
                  " return el('t3').className + ' ' + l.length;"),
    ("cl-toggle", "var l = el('t4').classList;"
                  " return [String(l.toggle('a')), String(l.toggle('a')),"
                  " String(l.toggle('z'))].join(',') + ' ' + el('t4').className;"),
    ("cl-toggle-force", "var l = el('t5').classList;"
                        " return [String(l.toggle('a', false)),"
                        " String(l.toggle('zz', true)), String(l.toggle('a', true))].join(',')"
                        " + ' ' + el('t5').className;"),
    ("cl-replace", "var l = el('t6').classList;"
                   " return [String(l.replace('a', 'aa')), String(l.replace('nope', 'x'))]"
                   ".join(',') + ' ' + el('t6').className;"),
    ("cl-index", "var l = el('t7').classList;"
                 " return [l[0], l[1], String(l[2]), String(l[-1])].join(',');"),
    ("cl-string", "var l = el('t8').classList;"
                  " return l.value + '|' + String(l) + '|'"
                  " + Object.prototype.toString.call(l);"),
    ("cl-iteration", "var l = el('t9').classList; var out = [];"
                     " Array.from(l).forEach(function (t) { out.push(t); });"
                     " var keys = []; for (var i = 0; i < l.length; i++) keys.push(l[i]);"
                     " return out.join('|') + ' ' + keys.join('|');"),
    # -- a NamedNodeMap and the attributes behind it
    ("attrs-length", "var a = el('t0').attributes;"
                     " return a.length + ' ' + a.item(0).name + ' '"
                     " + a.item(0).nodeName + ' ' + a.item(0).localName;"),
    ("attrs-named", "var a = el('t0').attributes;"
                    " return a.getNamedItem('data-x').value + ' '"
                    " + a['data-x'].value + ' ' + String(a.getNamedItem('nope'));"),
    ("attrs-after-set", "el('t1').setAttribute('title', 'T');"
                        " var a = el('t1').attributes;"
                        " return a.length + ' ' + a.item(a.length - 1).name + ' '"
                        " + a.getNamedItem('title').value;"),
    ("attrs-after-remove", "el('t2').removeAttribute('class');"
                           " return String(el('t2').hasAttribute('class')) + ' '"
                           " + el('t2').attributes.length + ' ' + el('t2').className;"),
    ("attrs-attr-node", "var n = el('t3').attributes.getNamedItem('data-x');"
                        " return String(n.nodeType) + ' ' + String(n.specified) + ' '"
                        " + String(n.ownerElement === el('t3')) + ' '"
                        " + String(n.value);"),
    # -- a DOMStringMap
    ("dataset", "var d = el('t4').dataset;"
                " return d.x + ' ' + JSON.stringify(Object.keys(d)) + ' '"
                " + String(d.nope);"),
    ("dataset-set", "el('t5').dataset.y = '2'; el('t5').dataset.x = '9';"
                    " return el('t5').getAttribute('data-y') + ' '"
                    " + el('t5').getAttribute('data-x') + ' '"
                    " + JSON.stringify(Object.keys(el('t5').dataset));"),
    ("dataset-delete", "delete el('t6').dataset.x;"
                       " return String(el('t6').hasAttribute('data-x')) + ' '"
                       " + String(el('t6').dataset.x);"),
    # -- live and static collections
    ("live-classname", "var n = document.getElementsByClassName('a');"
                       " var before = n.length; el('p2').className = 'a';"
                       " return before + '->' + n.length + ' ' + n[0].id;"),
    ("live-children", "var c = el('root').children; var before = c.length;"
                      " el('root').appendChild(document.createElement('i'));"
                      " return before + '->' + c.length + ' ' + c[0].nodeName + ' '"
                      " + c[c.length - 1].nodeName;"),
    ("live-childnodes", "var c = el('root').childNodes; var before = c.length;"
                        " el('root').appendChild(document.createTextNode('x'));"
                        " return before + '->' + c.length + ' '"
                        " + String(c[c.length - 1].nodeType);"),
    ("static-qsa", "var n = document.querySelectorAll('p'); var before = n.length;"
                   " el('root').appendChild(document.createElement('p'));"
                   " return before + '->' + n.length;"),
    ("named-item", "var ps = document.getElementsByTagName('p');"
                   " return String(ps.namedItem('p2')) + ' ' + String(ps.namedItem('nope'))"
                   " + ' ' + ps.length;"),
    ("nl-foreach", "var out = []; document.querySelectorAll('p').forEach(function (n) {"
                   " out.push(n.id); }); return out.join(',');"),
    # -- a relList, which is a DOMTokenList of its own
    ("rel-list", "var r = el('lk').relList;"
                 " return r.value + ' ' + r.length + ' ' + String(r.contains('alternate'))"
                 " + ' ' + String(r.contains('stylesheet'));"),
    # -- a token list as an attribute: assigning `value` rewrites the attribute,
    # -- and an element with no `class` at all creates one
    ("cl-value-setter", "var l = el('t0').classList; l.value = '  c   d ';"
                        " return el('t0').className + ' ' + l.length;"),
    ("cl-value-empty", "var l = el('t1').classList; l.value = '';"
                       " return JSON.stringify(el('t1').className) + ' '"
                       " + String(el('t1').hasAttribute('class'));"),
    ("cl-add-no-attribute", "var l = el('t2').classList; l.add('z');"
                            " return el('t2').getAttribute('class') + ' '"
                            " + el('t2').className;"),
    ("cl-remove-last", "var l = el('t3').classList; l.add('z'); l.remove('z');"
                       " return JSON.stringify(el('t3').getAttribute('class')) + ' '"
                       " + l.length + ' ' + el('t3').className;"),
    ("cl-iterators", "var l = el('t4').classList;"
                     " return [typeof l.forEach, typeof l.keys, typeof l.values,"
                     " typeof l.entries, typeof l[Symbol.iterator]].join(',');"),
    ("cl-entries", "var l = el('t5').classList; var n = 0;"
                   " var it = l.entries(); var e;"
                   " while (!(e = it.next()).done) n++; return String(n);"),
    # -- a DOMStringMap's two-way mirror
    ("dataset-camel", "el('t6').setAttribute('data-foo-bar', '2');"
                      " return el('t6').dataset.fooBar + ' '"
                      " + el('t6').getAttribute('data-foo-bar') + ' '"
                      " + JSON.stringify(Object.keys(el('t6').dataset));"),
    ("dataset-write-camel", "el('t7').dataset.fooBar = '9';"
                            " return el('t7').getAttribute('data-foo-bar') + ' '"
                            " + String(el('t7').dataset.fooBar);"),
    # -- a NamedNodeMap's order, which is the attribute order and not a sort
    ("attrs-order", "el('t8').setAttribute('a', '1'); el('t8').setAttribute('b', '2');"
                    " el('t8').setAttribute('a', '3'); var out = [];"
                    " for (var i = 0; i < el('t8').attributes.length; i++)"
                    " out.push(el('t8').attributes[i].name + '='"
                    " + el('t8').attributes[i].value); return out.join(',');"),
    ("attrs-created-node", "var a = document.createAttribute('data-k'); a.value = 'v';"
                           " el('t9').setAttributeNode(a);"
                           " return String(a.ownerElement.id) + ' '"
                           " + el('t9').getAttribute('data-k') + ' ' + String(a.nodeType);"),
    # -- a collection's item() and its index are the same entry
    ("children-item", "var c = el('root').children;"
                      " var i = document.createElement('i');"
                      " el('root').appendChild(i);"
                      " return String(c.item(c.length - 1) === i) + ' '"
                      " + String(c.item(99)) + ' ' + c.length;"),
    ("childnodes-item", "var c = el('root').childNodes;"
                        " return String(c.item(0) === c[0]) + ' ' + c.item(0).nodeName;"),
    ("static-tag", "var n = document.querySelectorAll('div');"
                   " return n.length + ' ' + Object.prototype.toString.call(n) + ' '"
                   " + String(n.item(0).id);"),
    ("rel-supports", "return String(el('lk').relList.supports('stylesheet')) + ' '"
                     " + String(el('lk').relList.supports('nope'));"),
]

MUTATIONS: list[tuple[str, str]] = [
    ("token-then-collection", "var l = el('t8').classList; l.add('c');"
                               " var n = document.getElementsByClassName('c');"
                               " return String(n.length) + ' ' + l.value + ' '"
                               " + n[0].id;"),
    ("attribute-then-map", "el('t9').setAttribute('data-z', '3');"
                           " return JSON.stringify(Object.keys(el('t9').dataset)) + ' '"
                           " + el('t9').dataset.z;"),
]

ERRORS: list[tuple[str, str]] = [
    ("empty-token", "el('t0').classList.add(''); return 'ok';"),
    ("space-token", "el('t0').classList.add('a b'); return 'ok';"),
    ("tab-token", "el('t0').classList.contains('a\\tb'); return 'ok';"),
    ("remove-empty-token", "el('t0').classList.remove(''); return 'ok';"),
    ("toggle-empty-token", "el('t0').classList.toggle(''); return 'ok';"),
    ("item-past-end", "var v = el('t0').classList.item(99); return 'ok ' + String(v);"),
]


# These fixed follow-ups run after the original seeded programme, on fresh,
# detached elements. They neither change the RNG stream nor any host queried by
# the original lane. Holding an attributes/dataset/classList object *before* a
# toggle asks whether that object observes the change, not just a fresh getter.
TOGGLE_READS: list[tuple[str, str]] = [
    ("toggle-cycle", "var a = e.toggleAttribute('data-flag');"
                     " var value = e.getAttribute('data-flag');"
                     " var b = e.toggleAttribute('data-flag');"
                     " return [a, JSON.stringify(value), b,"
                     " String(e.getAttribute('data-flag'))].join('|');"),
    ("toggle-preserve-value", "e.setAttribute('data-flag', 'kept');"
                              " var a = e.toggleAttribute('data-flag', true);"
                              " return a + '|' + e.getAttribute('data-flag');"),
    ("toggle-force-absent", "var a = e.toggleAttribute('data-flag', false);"
                            " return a + '|' + e.hasAttribute('data-flag') + '|'"
                            " + e.attributes.length;"),
    ("toggle-force-conversion", "var forces = [undefined, null, false, 0, '', NaN,"
                                " true, 1, 'x', {}, []]; var out = [];"
                                " for (var i = 0; i < forces.length; i++) {"
                                " e.removeAttribute('data-flag');"
                                " var a = e.toggleAttribute('data-flag', forces[i]);"
                                " e.setAttribute('data-flag', 'kept');"
                                " var b = e.toggleAttribute('data-flag', forces[i]);"
                                " out.push(a + ':' + b + ':'"
                                " + e.getAttribute('data-flag')); }"
                                " return out.join('|');"),
    ("toggle-html-case", "var a = e.toggleAttribute('DATA-X');"
                         " var name = e.attributes[0].name;"
                         " var b = e.toggleAttribute('data-x');"
                         " return [a, name, b, e.attributes.length].join('|');"),
    ("toggle-foreign-case", "e = document.createElementNS('http://www.w3.org/2000/svg', 'g');"
                            " var a = e.toggleAttribute('DATA-X');"
                            " var b = e.toggleAttribute('data-x');"
                            " return [a, b, e.attributes.length, e.attributes[0].name,"
                            " e.attributes[1].name].join('|');"),
    ("toggle-name-conversion", "var calls = 0; var name = {toString: function () {"
                               " calls++; return 'DATA-X'; }};"
                               " var a = e.toggleAttribute(name);"
                               " return [a, calls, e.attributes[0].name].join('|');"),
    ("toggle-map-live", "var map = e.attributes;"
                        " e.toggleAttribute('data-x'); var attr = map.getNamedItem('data-x');"
                        " attr.value = 'kept'; e.toggleAttribute('data-x', true);"
                        " var same = map.getNamedItem('data-x') === attr;"
                        " var value = attr.value; e.toggleAttribute('data-x', false);"
                        " return [same, value, map.length,"
                        " String(attr.ownerElement), String(map.getNamedItem('data-x'))].join('|');"),
    ("toggle-dataset-live", "var data = e.dataset; e.toggleAttribute('data-foo-bar');"
                            " var added = JSON.stringify(data.fooBar);"
                            " e.toggleAttribute('data-foo-bar');"
                            " return added + '|' + String(data.fooBar) + '|'"
                            " + Object.keys(data).length;"),
    ("toggle-tokens-live", "e.setAttribute('class', 'a b'); var list = e.classList;"
                           " e.toggleAttribute('class', true); var kept = list.value;"
                           " e.toggleAttribute('class'); var removed = list.length;"
                           " e.toggleAttribute('class');"
                           " return [kept, removed, list.length,"
                           " JSON.stringify(e.getAttribute('class'))].join('|');"),
]

TOGGLE_ERRORS: list[tuple[str, str]] = [
    ("toggle-missing-name", "e.toggleAttribute(); return 'ok';"),
    ("toggle-empty-name", "e.toggleAttribute(''); return 'ok';"),
    ("toggle-space-name", "e.toggleAttribute('bad name'); return 'ok';"),
    # Validation precedes even the no-op false/absent branch.
    ("toggle-invalid-name-false", "e.toggleAttribute('bad/name', false); return 'ok';"),
]


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for name, _ in READS + TOGGLE_READS:
        entries.append({"group": "read", "kind": "read", "text": name})
    for name, _ in MUTATIONS:
        entries.append({"group": "mutation", "kind": "mutation", "text": name})
    for name, _ in ERRORS + TOGGLE_ERRORS:
        entries.append({"group": "error", "kind": "error", "text": name})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    rng = random.Random(f"collections:{seed}:{index}")
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('col:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["col", f"read:{name}"])
        decl[f"col:read:{name}"] = name
    name, body = mutation
    lines.append(f"OUT('col:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["col", f"mut:{name}"])
    decl[f"col:mut:{name}"] = name
    for name, body in ERRORS:
        lines.append(f"OUT('col:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["col", f"err:{name}"])
        decl[f"col:err:{name}"] = name

    for kind, questions in (("read", TOGGLE_READS), ("err", TOGGLE_ERRORS)):
        for name, body in questions:
            lines.append(f"OUT('col:{kind}:{name} | hits=' + safe(function () {{ "
                         f"var e = document.createElement('div'); {body} }}));")
            asks.append(["col", f"{kind}:{name}"])
            decl[f"col:{kind}:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>collections case</title>"
            '<link id="lk" rel="Stylesheet alternate" href="x.css"></head><body>'
            f'<div id="root">{TREE}</div>{HOSTS}' + CANARY_HTML + "</body></html>")

    # The mutation control's page: the token `b` on the first host renamed, on the
    # page the engine alone reads. `class="a b"` is on ten hosts, so the change is
    # made to `t0`'s attribute alone, by its whole element text.
    perturb = None
    old, new = '<div id="t0" class="a b" data-x="1">', '<div id="t0" class="a q" data-x="1">'
    if html.count(old) == 1:
        perturb = {"field": "html", "old": old, "new": new,
                   "asks": [[element, key] for element, key in asks
                            if element == "col" and key.startswith("read:")
                            and not key.startswith("read:toggle-")]}

    return {"name": f"case-{index:04d}", "html": html, "code": "\n".join(lines) + "\n",
            "asks": asks, "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the collections differential's cases")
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
