"""The corpus of the declaration-list differential: the text a `style` attribute holds.

Phases 806 and 814 ask what a declaration computes to and what the
`CSSStyleDeclaration` a script writes with does. This asks the parser underneath
both: a declaration list is a string a page writes, an error-recovery procedure
consumes, and a serialiser writes back canonically, and each of those steps has
an answer two references can be asked for.

One case is a page of elements carrying `style` attributes drawn from the
vocabulary below, and a program that reads each one back three ways — the
serialisation (`style.cssText`), the count (`style.length`), the attribute the
page wrote (`getAttribute('style')`) — and, for the first property each list
names, the declaration's own value and the computed value. The element is not
otherwise styled, so what the attribute did is the whole of the answer.

    python3 tools/computed/declarations.py --vocabulary
    python3 tools/computed/declarations.py --case 3 --show
"""

from __future__ import annotations

import argparse
import html
import json
import random
import re

#: What the two references must both read on a page with nothing on it.
CANARY = (("canary", "cssText", "margin-top: 7px;"),
          ("canary-off", "cssText", ""),
          ("canary-off", "length", "0"))

#: One declaration, and the property it names.
VALID = (
    "color: red", "margin-top: 7px", "width: 40px", "display: flex", "opacity: 0.5",
    "z-index: 3", "font-weight: bold", "letter-spacing: 2px", "border-top-width: 7px",
    "text-align: center", "padding: 4px 8px", "margin: 1px 2px 3px",
    "border: 2px solid red", "font: italic 12px serif", "background: red no-repeat",
    "flex: 1 1 auto", "gap: 2px 4px", "inset: 1px 2px", "overflow: hidden auto",
    "text-decoration: underline dotted red", "list-style: square inside",
    "grid-template-columns: 1fr 2fr", "transition: opacity 1s", "place-items: center",
    "width: 0", "transform: none", "color: inherit", "color: currentcolor",
    "width: calc(10px + 2em)", "width: min(10px, 2em)", "width: max(10px, 2em)",
    "content: \"a;b\"", "content: 'x'", "background: url(a.png)",
    "background-image: url(\"a b.png\")", "color: rgb(1 2 3 / 50%)", "color: #ABC",
)

#: Two declarations of one property: which one survives, and with what priority.
DUPLICATES = (
    "color: red; color: blue",
    "color: red !important; color: blue",
    "color: red; color: blue !important",
    "width: 40px; width: 50px",
    "margin-top: 1px; margin-top: 0",
    "color: red; COLOR: blue",
    "color: red !important; color: blue !important",
)

#: Text a parser has to recover from.
MALFORMED = (
    "color:", "color", ": red", "color: red; nonsense: 3",
    "margin: 1px 2px 3px 4px 5px", "color: red !important junk",
    "color: red ! important", 'content: "unclosed', "background: url(",
    "width: calc(", "color: rgb(1,2,3", "margin: )", "color: red; ; color: blue",
    "width: 1e3px", "width: 10", "z-index: 3.5", "color: red }", ";;;",
    "color: red;;;", "color: red; color:", "color:;",
)

#: Whitespace, comments and case: what the parser throws away and what it keeps.
FURNITURE = (
    "/* c */ color: red", "color/**/:red", "  color  :  red  ", "color: red ;",
    "COLOR: RED", "Color: Red", "color: RED", "  margin-top:7px  ",
)

#: Escapes: a property name and a value written so that they are the same name.
ESCAPES = (
    "\\63 olor: red", "color: \\72 ed", 'content: "\\22 x"', "COLOR: \\52 ed",
)

#: Custom properties, which are case-sensitive and may hold blocks.
CUSTOM = (
    "--x: 7px", "--X: 7px", "--x: ", "--x: { a: b }", "--x: 7px; color: var(--x)",
    "--x:7px;--y:8px", "--x: 7px; --x: 8px",
)

#: Names no implementation knows, and names one of them knows by another name.
UNKNOWN = ("-moz-appearance: 7px", "-webkit-box-shadow: 7px", "foo: 3", "floaty: left")

#: Declaration boundaries where tokenization, recovery and priority interact.
# The four-component margin with comments is deliberately not in this lane yet:
# Litebird rejects it while both references accept it, so it needs an engine fix
# before it can join a zero-debt corpus. The one-reference-only custom-property
# !important+junk case is excluded for the opposite reason: the oracles disagree.
BOUNDARIES = (
    "color:red;color:blue", "color:red; width: 1px", "color:red width:1px",
    "color: red; nonsense; width: 2px", "color: red; : blue; width: 2px",
    "color: red; width:; height: 3px", "color: red;;; width: 2px",
    "color: red /* before semicolon */ ; width: 2px",
    "color/**/:/**/red", "color: red/**/!important",
    "color: red !important/**/", "color: red !important/**/ junk",
    "color: red ! IMPORTANT", "color: red !important !important",
    "color: red ! important", "color: red !important; color: blue",
    "color: red; color: blue !important; color: green",
    'content: "a;b:c"', 'content: "x !important"; color: red',
    'font-family: "A; B", serif', 'content: "a\\\";b:c"',
    "width: calc(1px + (2px * 3))", "width: calc(1px + 2px); height: 3px",
    "color: red; /* unterminated",
    "color: red; /* ; : !important */ width: 2px",
)

#: Custom properties preserve token streams that ordinary declarations reject.
# A repeated custom property after another name is held back: the references
# agree but Litebird currently emits it in a different CSSOM order.
# So is a comment inside a custom property's value, at any door: the token
# stream is what the references keep and this engine strips, which is
# docs/tasks/1315-comment-token-boundaries.md, and the `setProperty` door
# refusing a value with a top-level semicolon (`--x: {a}; color: red`), which
# is the value parser and not this list.
#
# The block-valued lists joined the corpus with the nest level of
# `parse_declarations` turned on for the doors a page writes through:
# `--x: { a: b; c: d }` is one declaration whose value is the block, and a `}`
# with nothing open is the parse error that drops the declaration it sits in.
#
# The `var()` calls joined them with the argument scan of CSS Variables 1 §3
# turned on in both parsers: a semicolon at the top level of a variable's
# argument list ends the value instead of filling in a fallback, and a call with
# nothing to substitute is not a call, so either one leaves no declaration.
# `--x: func(a;b)` and `--x: (a; b)` are the controls — a plain function and a
# parenthesis are not a variable — and the ordinary property next to a custom one
# is the cascade's side of it: the width is the page's own, not the fallback.
CUSTOM_BOUNDARIES = (
    "--x: red; color: var(--x)", "--x: func(a;b)",
    '--x: "a;b:c"', "--x: !important", "--x: red !important",
    "--x: ;", "--x: {}", "--x: {", "--x: (a; b)",
    "--x: red; --x: blue", "--x: red; --X: blue",
    "--x: red!important", "--x: red ! important",
    "--x: { a: b; c: d }", "--x: {a; top: 7px}", "--x: [a; b]",
    "--x: {{a; b}}", "--x: a} b; color: red",
    "--x: var(--y, 1px; 2px)", "--x: calc(var())", "--x: var()",
    "--x: url(var(a;b))", "--x: (var(a; b))", "--x: VAR(a; b)",
    "--x: var(a;b", "color: var(--y, 1px; 2px); width: 25px",
    "--x: { a: b; c: d }; width: calc(var(a; b))", "--x: var(--a,); color: red",
    # What an escape does to the name before a bracket (CSS Syntax 3 §4.3.4): an
    # escaped character is a name character, so `a\var()` is the function `avar`
    # and `foo\2d var()` is `foo-var`, neither of them a variable — while the one
    # whitespace a hex escape takes with it is not a boundary, so `\76 ar(a; b)`
    # *is* `var(a; b)`, and `foo\2d  var()` with a second space is the variable
    # after a name that ended.
    "--x: a\\var(); color: red", "--x: a\\var(--y; 1px); color: red",
    "--x: \\76 ar(a; b); color: red", "--x: foo\\2d  var(); color: red",
    # `--x: foo\2d var()` is in since Phase 1555: it was held back by the other
    # half of finding 1514's open cause, the cascade reading the substring `var(`
    # and so the name `var` after the whitespace a hex escape took. The four values
    # after it are the same rule at the same door, from the other side: `var`
    # written as an escape is the function (`\76 ar(--y)` is a reference, and the
    # name `var(--\79)` gives is `--y`), and `var` written inside a longer token is
    # not (`1var(--y)` is one dimension with the unit `var`, `#var(--y)` a hash and
    # `@var(--y)` an at-keyword — a `;` inside any of the three is the end of the
    # declaration, because none of them opened a function block).
    "--x: foo\\2d var(); color: red", "--x: \\76 ar(--y); color: red",
    "--x: var(--\\79); --y: 5px; color: red",
    "--x: 1var(--y); color: red", "--x: #var(--y); color: red",
    "--x: @var(--y); color: red",
)


def _first_property(text: str) -> str:
    """The property the first declaration names, for the value questions.

    A list that names nothing (``;;;``) asks about `color`, whose value is then
    the empty string in all three implementations — which is the answer to
    "what did this list do", asked about a property it did not mention.
    """
    for chunk in text.split(";"):
        name, colon, _ = chunk.partition(":")
        if colon:
            name = name.strip()
            if name:
                return name
    return "color"


def vocabulary() -> list[dict]:
    """Every declaration list the corpus holds, with the property it names."""
    out = []
    for group, texts in (("valid", VALID), ("duplicates", DUPLICATES),
                         ("malformed", MALFORMED), ("furniture", FURNITURE),
                         ("escapes", ESCAPES), ("custom", CUSTOM),
                         ("unknown", UNKNOWN), ("boundaries", BOUNDARIES),
                         ("custom-boundaries", CUSTOM_BOUNDARIES)):
        for text in texts:
            out.append({"group": group, "text": text, "prop": _first_property(text)})
    return out


def _element(element: str, text: str) -> str:
    return f'<div id="{element}" style="{html.escape(text, quote=True)}"></div>'


def _asks(element: str, prop: str) -> list[tuple[str, str]]:
    """The five questions one element is asked, in the order it is asked them."""
    return [
        ("cssText", "s.cssText"),
        ("length", "s.length"),
        ("attr", f"document.getElementById('{element}').getAttribute('style')"),
        ("value", f"s.getPropertyValue({json.dumps(prop)})"),
        ("computed", f"getComputedStyle(document.getElementById('{element}'))"
                     f".getPropertyValue({json.dumps(prop)})"),
    ]


def make_case(seed: int, index: int, size: int = 0) -> dict:
    """One page of declaration lists, and the program that reads them back."""
    rng = random.Random(f"{seed}:{index}")
    pool = vocabulary()
    wanted = size or rng.randint(4, 7)
    chosen = rng.sample(pool, min(wanted, len(pool)))
    elements = [f"q{number}" for number in range(len(chosen))]
    html = [_element(element, entry["text"]) for element, entry in zip(elements, chosen)]
    html.append('<div id="canary" style="margin-top: 7px"></div>')
    html.append('<div id="canary-off"></div>')
    lines = ["function OUT(s) { console.log(s); }"]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for element, entry in zip(elements, chosen):
        lines.append(f"var s = document.getElementById('{element}').style;")
        for suffix, expr in _asks(element, entry["prop"]):
            lines.append(f"OUT('{element}:{suffix} | hits=' + String({expr}));")
            asks.append([element, suffix])
            decl[f"{element}:{suffix}"] = f"style={entry['text']!r}"
        decl[f"{element}:value"] = f"style={entry['text']!r}, ask {entry['prop']}"
    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.append("OUT('canary:cssText | hits=' + String("
                 "document.getElementById('canary').style.cssText));")
    lines.append("OUT('canary-off:cssText | hits=' + String("
                 "document.getElementById('canary-off').style.cssText));")
    lines.append("OUT('canary-off:length | hits=' + String("
                 "document.getElementById('canary-off').style.length));")
    page = ("<!DOCTYPE html><html><head><title>declaration list case</title></head><body>"
            + "".join(html) + "</body></html>")
    programme = "\n".join(lines) + "\n"
    # The mutation control's page: one element's declaration list moved to another
    # list of the same group, on the page the engine sees only. The five answers
    # that element is asked are the ones that may move; everything else must not.
    perturb = None
    for element, entry in zip(elements, chosen):
        others = [other for other in pool if other["prop"] == entry["prop"]
                  and other["text"] != entry["text"]]
        if not others:
            continue
        other = rng.choice(others)["text"]
        old = _element(element, entry["text"])
        new = _element(element, other)
        if page.count(old) != 1:
            continue
        perturb = {"field": "html", "old": old, "new": new,
                   "asks": [[element, suffix] for suffix, _ in _asks(element, entry["prop"])],
                   "doc": f"{entry['text']!r} moved to {other!r}"}
        break
    return {"name": f"case-{index:04d}", "html": page, "code": programme,
            "asks": asks, "decl": decl, "lists": [entry["text"] for entry in chosen],
            "perturb": perturb}


def make_cases(count: int, seed: int, size: int = 0) -> list[dict]:
    return [make_case(seed, i, size) for i in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the declaration-list differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="lists per case (0: four to seven)")
    parser.add_argument("--case", type=int, default=0)
    parser.add_argument("--show", action="store_true")
    parser.add_argument("--vocabulary", action="store_true")
    args = parser.parse_args(argv)
    if args.vocabulary:
        entries = vocabulary()
        groups: dict[str, int] = {}
        for entry in entries:
            groups[entry["group"]] = groups.get(entry["group"], 0) + 1
        print(f"lists      {len(entries)}")
        print("groups     " + ", ".join(f"{name} {count}" for name, count in sorted(groups.items())))
        print(f"answers    {len(entries) * 5} in the whole vocabulary")
        return 0
    if args.case:
        case = make_case(args.seed, args.case, args.size)
        if args.show:
            print(case["html"])
            print("---")
            print(case["code"])
        else:
            print(json.dumps(case, indent=1))
        return 0
    print(json.dumps(make_cases(args.count, args.seed, args.size)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
