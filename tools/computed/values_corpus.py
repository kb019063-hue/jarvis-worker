"""The values differential's cases: one declaration, every door it can be written at.

The lanes before this one asked *what* a declaration computes to (806, 814, 847,
853). This asks something narrower and, it turns out, harder: **what comes back out**
— `getPropertyValue` after `setProperty`, the same value after `cssText`, after the
`style` attribute, and after `insertRule`, plus `getComputedStyle`, `length` and
`item`, the priority, and whether a value written back through `cssText` is a fixed
point.

The shapes are chosen where a value is not a token but a *structure*: shorthands
that must be reordered (`columns` is `column-width || column-count`, so `2 100px`
is `100px 2`), a flexible box (`flex: 1` is `1 1 0%`), two-axis `border-radius`
(`50% / 25%`, which has no single-length form at all), `font` with its line-height
after a slash, `grid-area` split into four longhands, `overflow` split into two,
`list-style` reordered, colours normalised from a name or `hsl()` to `rgb()`, `0`
given a unit, and `+1px`/`.5px` normalised. Each is asked through every door in the
first paragraph, so a defect in one door cannot hide behind a neighbour.

Every question builds its own element and appends it (a `getComputedStyle` needs a
document), so no question sees another's declarations.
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

#: `SPAN` is the one length the mutation control rewrites; every question that asks
#: about a column width uses it, and no other question mentions it.
HELPERS = (
    "var SPAN = '100px';",
    "function mk() { var d = document.createElement('div');"
    " document.body.appendChild(d); return d; }",
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
    "function read(e, p) { return e.style.getPropertyValue(p); }",
)

READS: list[tuple[str, str]] = [
    # -- a shorthand that must be reordered, and the longhands behind it
    ("columns-two-then-width", "var e = mk(); e.style.setProperty('columns', '2 ' + SPAN);"
                               " return read(e, 'columns') + '|' + read(e, 'column-count')"
                               " + '|' + read(e, 'column-width');"),
    ("columns-width-then-two", "var e = mk(); e.style.setProperty('columns', SPAN + ' 2');"
                               " return read(e, 'columns') + '|' + read(e, 'column-count')"
                               " + '|' + read(e, 'column-width');"),
    ("columns-count-only", "var e = mk(); e.style.setProperty('columns', '2');"
                           " return read(e, 'columns') + '|' + read(e, 'column-count');"),
    ("columns-auto-width", "var e = mk(); e.style.setProperty('columns', 'auto ' + SPAN);"
                           " return read(e, 'columns') + '|' + read(e, 'column-width');"),
    ("columns-two-counts", "var e = mk(); e.style.setProperty('columns', '2 3');"
                           " return '[' + read(e, 'columns') + ']';"),
    ("columns-longhands-first", "var e = mk(); e.style.setProperty('column-width', '10px');"
                                " e.style.setProperty('column-count', '3');"
                                " return read(e, 'columns') + '|' + e.style.cssText;"),
    ("columns-in-a-rule", "var s = new CSSStyleSheet();"
                          " s.insertRule('x { columns: 2 ' + SPAN + ' }');"
                          " return s.cssRules[0].cssText;"),
    # -- two-axis border-radius
    ("radius-slash", "var e = mk(); e.style.setProperty('border-radius', '10px / 20px');"
                     " return read(e, 'border-radius') + '|'"
                     " + read(e, 'border-top-left-radius');"),
    ("radius-slash-four", "var e = mk(); e.style.setProperty('border-radius',"
                          " '1px 2px / 3px 4px');"
                          " return read(e, 'border-radius') + '|'"
                          " + read(e, 'border-top-left-radius');"),
    ("radius-longhand-two", "var e = mk(); e.style.setProperty('border-top-left-radius',"
                            " '50% 25%');"
                            " return read(e, 'border-top-left-radius') + '|' + e.style.cssText;"),
    ("radius-slash-csstext", "var e = mk(); e.style.cssText = 'border-radius: 50% / 25%';"
                             " return e.style.cssText + '|'"
                             " + read(e, 'border-radius');"),
    ("radius-slash-attribute", "var e = mk();"
                               " e.setAttribute('style', 'border-radius: 50% / 25%');"
                               " return e.getAttribute('style') + '|'"
                               " + read(e, 'border-radius');"),
    ("radius-slash-rule", "var s = new CSSStyleSheet();"
                          " s.insertRule('x { border-radius: 50% / 25% }');"
                          " return s.cssRules[0].cssText + '|'"
                          " + s.cssRules[0].style.getPropertyValue('border-radius');"),
    ("radius-slash-computed", "var e = mk();"
                              " e.style.setProperty('border-radius', '50% / 25%');"
                              " return getComputedStyle(e).getPropertyValue('border-radius');"),
    # -- the shorthands that were already right, kept as the floor
    ("radius-one", "var e = mk(); e.style.setProperty('border-radius', '50%');"
                   " return read(e, 'border-radius') + '|'"
                   " + read(e, 'border-top-left-radius');"),
    ("font", "var e = mk(); e.style.setProperty('font', 'italic bold 12px/1.5 serif');"
             " return read(e, 'font') + '|' + ['font-style', 'font-weight', 'font-size',"
             " 'line-height', 'font-family'].map(function (p) { return read(e, p); })"
             ".join(',');"),
    ("flex-one", "var e = mk(); e.style.setProperty('flex', '1');"
                 " return read(e, 'flex') + '|' + read(e, 'flex-grow') + '|'"
                 " + read(e, 'flex-basis');"),
    ("grid-area", "var e = mk(); e.style.setProperty('grid-area', 'a / b / c / d');"
                  " return read(e, 'grid-area') + '|'"
                  " + ['grid-row-start', 'grid-column-start', 'grid-row-end',"
                  " 'grid-column-end'].map(function (p) { return read(e, p); }).join(',');"),
    ("list-style", "var e = mk(); e.style.setProperty('list-style', 'square inside');"
                   " return read(e, 'list-style') + '|' + read(e, 'list-style-type')"
                   " + '|' + read(e, 'list-style-position');"),
    ("overflow", "var e = mk(); e.style.setProperty('overflow', 'hidden auto');"
                 " return read(e, 'overflow') + '|' + read(e, 'overflow-x') + '|'"
                 " + read(e, 'overflow-y');"),
    ("text-decoration", "var e = mk();"
                        " e.style.setProperty('text-decoration', 'underline dotted red');"
                        " return read(e, 'text-decoration') + '|'"
                        " + read(e, 'text-decoration-line') + '|'"
                        " + read(e, 'text-decoration-style') + '|'"
                        " + read(e, 'text-decoration-color');"),
    ("margin-four", "var e = mk(); e.style.setProperty('margin', '1px 2px 3px 4px');"
                    " return read(e, 'margin') + '|' + ['margin-top', 'margin-right',"
                    " 'margin-bottom', 'margin-left'].map(function (p) { return read(e, p); })"
                    ".join(',');"),
    ("inset", "var e = mk(); e.style.setProperty('inset', '1px auto');"
              " return read(e, 'inset') + '|' + read(e, 'top') + '|' + read(e, 'right');"),
    # -- colours and numbers, normalised
    ("colour-name", "var e = mk(); e.style.setProperty('color', 'RED');"
                    " return read(e, 'color') + '|' + e.style.cssText;"),
    ("colour-hex", "var e = mk(); e.style.setProperty('color', '#FF0000');"
                   " return read(e, 'color');"),
    ("colour-hsl", "var e = mk(); e.style.setProperty('color', 'hsl(0, 100%, 50%)');"
                   " return read(e, 'color');"),
    ("length-zero", "var e = mk(); e.style.setProperty('width', '0');"
                    " return read(e, 'width');"),
    ("length-dot-five", "var e = mk(); e.style.setProperty('width', '.5px');"
                        " return read(e, 'width');"),
    ("length-plus-one", "var e = mk(); e.style.setProperty('width', '+1px');"
                        " return read(e, 'width');"),
    ("length-calc", "var e = mk(); e.style.setProperty('width', 'calc(100% - 2px)');"
                    " return read(e, 'width');"),
    ("length-var", "var e = mk(); e.style.setProperty('width', 'var(--w)');"
                   " return read(e, 'width') + '|' + e.style.cssText;"),
    ("indexed-access", "var e = mk();"
                        " e.style.cssText = 'margin-top: 1px; color: blue';"
                        " return e.style[0] + '|' + e.style[1] + '|' + e.style.length;"),
    ("property-case", "var e = mk(); e.style.setProperty('FONT-SIZE', '12PX');"
                      " return read(e, 'font-size') + '|' + e.style.cssText;"),
    # -- the doors themselves
    ("door-csstext", "var e = mk(); e.style.cssText = 'margin: 1px 2px 3px 4px';"
                     " return read(e, 'margin') + '|' + e.style.cssText;"),
    ("door-attribute", "var e = mk();"
                       " e.setAttribute('style', 'margin:1px 2px 3px 4px');"
                       " return read(e, 'margin') + '|' + e.style.cssText;"),
    ("door-rule", "var s = new CSSStyleSheet();"
                  " s.insertRule('x { margin: 1px 2px 3px 4px }');"
                  " return s.cssRules[0].style.getPropertyValue('margin') + '|'"
                  " + s.cssRules[0].cssText;"),
    ("door-computed", "var e = mk(); e.style.setProperty('margin', '1px 2px 3px 4px');"
                      " var c = getComputedStyle(e);"
                      " return c.getPropertyValue('margin') + '|'"
                      " + c.getPropertyValue('margin-left') + '|' + c.marginTop;"),
    ("door-length", "var e = mk(); e.style.cssText = 'margin: 1px 2px; color: red';"
                    " var out = []; for (var i = 0; i < e.style.length; i++)"
                    " out.push(e.style.item(i));"
                    " return e.style.length + ' ' + out.join(',');"),
    ("door-priority", "var e = mk(); e.style.setProperty('color', 'red', 'important');"
                      " return read(e, 'color') + ' '"
                      " + e.style.getPropertyPriority('color') + ' ' + e.style.cssText;"),
    ("door-roundtrip", "var e = mk();"
                       " e.style.cssText = 'font: italic bold 12px/1.5 serif';"
                       " var once = e.style.cssText; var f = mk();"
                       " f.style.cssText = once;"
                       " return (once === f.style.cssText) + ' ' + once;"),
]

MUTATIONS: list[tuple[str, str]] = [
    ("width-rewritten", "var e = mk(); e.style.setProperty('columns', '2 ' + SPAN);"
                        " var f = mk(); f.style.setProperty('column-width', SPAN);"
                        " return read(e, 'columns') + '|' + read(f, 'column-width')"),
    ("width-in-a-rule", "var s = new CSSStyleSheet();"
                        " s.insertRule('x { column-width: ' + SPAN + ' }');"
                        " return s.cssRules[0].cssText"),
]

ERRORS: list[tuple[str, str]] = [
    ("unknown-property", "var e = mk(); e.style.setProperty('nonsense', '1px');"
                         " return '[' + e.style.getPropertyValue('nonsense') + ']'"
                         " + ' ' + e.style.cssText;"),
    ("bad-priority", "var e = mk(); e.style.setProperty('color', 'red', 'urgent');"
                     " return '[' + e.style.getPropertyValue('color') + ']';"),
    ("remove-missing", "var e = mk(); e.style.setProperty('color', 'red');"
                       " return '[' + e.style.removeProperty('width') + ']'"
                       " + ' ' + read(e, 'color');"),
    ("unclosed-value", "var e = mk(); e.style.setProperty('width', 'calc(1px');"
                       " return '[' + e.style.getPropertyValue('width') + ']';"),
    ("unclosed-calc-sum", "var e = mk(); e.style.width = 'calc(1px + 2px';"
                         " return e.style.width + '|' + e.style.cssText;"),
    ("unclosed-calc-nested", "var e = mk(); e.style.cssText = 'width: calc(calc(1px';"
                            " return e.style.width + '|' + e.style.cssText;"),
    ("unclosed-calc-invalid", "var e = mk(); e.style.width = '10px';"
                             " e.style.setProperty('width', 'calc(1px +'); return e.style.width;"),
    ("unclosed-calc-bang", "var e = mk(); e.style.cssText = 'width: calc(1px !important';"
                          " return e.style.cssText;"),
    ("unclosed-calc-comment-boundary", "var e = mk();"
                                      " e.style.cssText = 'width/*:*/: calc(1/**/px';"
                                      " return e.style.cssText;"),
    ("shorthand-with-important", "var e = mk();"
                                 " e.style.setProperty('margin', '1px 2px', 'important');"
                                 " return read(e, 'margin') + ' '"
                                 "+ e.style.getPropertyPriority('margin');"),
    ("item-past-the-end", "var e = mk(); e.style.cssText = 'color: red';"
                           " return '[' + String(e.style.item(5)) + ']'"
                           " + ' ' + String(e.style[5]) + ' ' + e.style.length;"),
    ("empty-value", "var e = mk(); e.style.setProperty('color', 'red');"
                    " e.style.setProperty('color', '');"
                    " return '[' + e.style.getPropertyValue('color') + ']';"),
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
    rng = random.Random(f"values:{seed}:{index}")
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('va:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["va", f"read:{name}"])
        decl[f"va:read:{name}"] = name
    name, body = mutation
    lines.append(f"OUT('va:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["va", f"mut:{name}"])
    decl[f"va:mut:{name}"] = name
    for name, body in ERRORS:
        lines.append(f"OUT('va:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["va", f"err:{name}"])
        decl[f"va:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>values case</title></head><body>"
            '<div id="host"></div>' + CANARY_HTML + "</body></html>")
    code = "\n".join(lines) + "\n"

    # The mutation control's move: the one length every column question uses becomes
    # a different length, and only the answers that read it may move.
    perturb = None
    old, new = "var SPAN = '100px';", "var SPAN = '200px';"
    if code.count(old) == 1:
        perturb = {"field": "code", "old": old, "new": new,
                   "asks": [[element, key] for element, key in asks
                            if element == "va"]}

    return {"name": f"case-{index:04d}", "html": html, "code": code,
            "asks": asks, "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the values differential's cases")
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
