"""The corpus of the computed-style differential: declarations, and what reads back.

One case is one page. The page holds a handful of elements, each with one
declaration of its own, and a program that asks `getComputedStyle` about every
element and the properties its declaration touches. The same page and the same
program are run by Litebird, by jsdom and by Blink, and the lane grades the
answers where the two references agree with each other.

This is the selector differential's shape (Phases 733, 751, 773 and 781) pointed
at a different question. There, one property marked what a selector selected;
here, the property *is* the question. Nothing is recorded: a case carries its
page, its program and the list of `(element, property)` answers it will be
graded on, and nothing else.

Usage
-----
    python3 tools/computed/corpus.py --count 200 --seed 1
    python3 tools/computed/corpus.py --case 7 --show
    python3 tools/computed/corpus.py --vocabulary

Every table below was measured against the two references before it was used:
a value the two of them read differently (a percentage `width`, a `vw` length, an
`ex`, a percentage `line-height`, a `transform`, a `box-shadow`) is not in the
vocabulary, because a question the references cannot agree on grades nothing —
`docs/findings/806-…` records those measurements. The two that only show up
through a *shorthand* (`background` with a `url()`, whose absolute URL one
reference writes out) are left out of the shorthand's value list for the same
reason.
"""

from __future__ import annotations

import argparse
import json
import random

# --------------------------------------------------------------------------- #
# The vocabulary
# --------------------------------------------------------------------------- #

#: A length. `cm`, `mm` and `q` are not in it: the two references agree on the
#: quantity and disagree on the last digits (`1cm` is 37.7952755906px, and Blink
#: quantises it to 1/64px), so a question asked in them grades nothing. A
#: percentage is not in it either, for a larger reason: Blink resolves one against
#: the containing block (`50%` of a 784px body is 392px) and jsdom leaves the text.
LEN = ("7px", "0", "3.5px", "2em", "1rem", "1in", "12pt", "6pc", "calc(10px + 2em)")
#: The same, under the name the inset and margin tables use.
LEN_PCT = LEN

#: Properties whose value is a length or a percentage, and nothing else.
LEN_PROPS = {
    "margin-top": LEN_PCT, "margin-left": LEN_PCT, "padding-top": LEN_PCT,
    "padding-left": LEN_PCT, "top": LEN_PCT, "right": LEN_PCT, "bottom": LEN_PCT,
    "left": LEN_PCT, "text-indent": LEN_PCT, "letter-spacing": LEN,
    "word-spacing": LEN, "border-top-left-radius": LEN, "column-gap": LEN,
    "row-gap": LEN, "outline-offset": LEN, "scroll-margin-top": LEN,
    "scroll-padding-left": LEN + ("10%", "auto"), "perspective": LEN + ("none",),
    "flex-basis": LEN + ("auto", "content"),
}
#: A size: the two references resolve a percentage against a layout this corpus
#: does not have, so only lengths are asked of these.
SIZE_PROPS = {"width": LEN, "height": LEN, "min-width": LEN, "max-width": LEN,
              "min-height": LEN, "max-height": LEN + ("none",)}

KEYWORD_PROPS = {
    "display": ("block", "inline", "inline-block", "flex", "grid", "none", "contents",
                "inline flow-root", "inline flex", "inline grid", "table", "list-item"),
    "position": ("static", "relative", "absolute", "fixed", "sticky"),
    "float": ("left", "right", "none"),
    "clear": ("both", "left", "right", "none"),
    "visibility": ("visible", "hidden", "collapse"),
    "overflow-x": ("visible", "hidden", "scroll", "auto", "clip"),
    "overflow-y": ("visible", "hidden", "scroll", "auto", "clip"),
    "box-sizing": ("content-box", "border-box"),
    "text-align": ("left", "right", "center", "justify", "start", "end"),
    "text-transform": ("none", "uppercase", "lowercase", "capitalize"),
    "white-space": ("normal", "pre", "nowrap", "pre-wrap", "pre-line", "break-spaces"),
    "word-break": ("normal", "break-all", "keep-all"),
    "overflow-wrap": ("normal", "break-word", "anywhere"),
    "hyphens": ("none", "manual", "auto"),
    "list-style-type": ("disc", "square", "circle", "none", "decimal", "lower-roman"),
    "cursor": ("auto", "pointer", "default", "text", "move", "not-allowed"),
    "direction": ("ltr", "rtl"),
    "font-style": ("normal", "italic", "oblique"),
    "font-kerning": ("auto", "normal", "none"),
    "table-layout": ("auto", "fixed"),
    "caption-side": ("top", "bottom"),
    "empty-cells": ("show", "hide"),
    "border-collapse": ("collapse", "separate"),
    "mix-blend-mode": ("normal", "multiply", "screen", "overlay"),
    "isolation": ("auto", "isolate"),
    "object-fit": ("fill", "contain", "cover", "none", "scale-down"),
    "pointer-events": ("auto", "none"),
    "user-select": ("auto", "none", "text", "all"),
    "scroll-behavior": ("auto", "smooth"),
    "resize": ("none", "both", "horizontal", "vertical"),
    "text-rendering": ("auto", "optimizeSpeed", "optimizeLegibility", "geometricPrecision"),
    "writing-mode": ("horizontal-tb",),
    "border-top-style": ("none", "hidden", "solid", "dashed", "dotted", "double",
                         "groove", "ridge", "inset", "outset"),
    "outline-style": ("none", "solid", "dashed", "dotted", "double", "auto"),
}

NUMBER_PROPS = {
    "opacity": ("0", "0.5", "1", "0.25"),
    "z-index": ("auto", "0", "3", "-1"),
    "flex-grow": ("0", "1", "2.5"),
    "flex-shrink": ("0", "1", "3"),
    "order": ("0", "-1", "2"),
    "tab-size": ("4", "8"),
    "orphans": ("1", "2", "3"),
    "widows": ("1", "2", "3"),
    "line-height": ("normal", "1.5", "20px"),
}

COLORS = ("#123456", "#abc", "red", "transparent", "rgb(1 2 3 / 50%)",
          "rgba(1, 2, 3, 0.5)", "hsl(120 50% 50%)", "rgb(0, 0, 0)")
COLOR_PROPS = {
    "color": COLORS, "background-color": COLORS, "border-top-color": COLORS,
    "outline-color": COLORS, "caret-color": COLORS, "accent-color": COLORS,
    "text-decoration-color": COLORS,
}

BORDER_WIDTH_PROPS = {"border-top-width": ("thin", "medium", "thick", "7px", "0", "3.7px"),
                      "outline-width": ("thin", "medium", "thick", "7px", "0", "3.7px")}
#: A width is only a width when something draws it: the value is asked with the
#: style that makes it a border, and again with `none` beside it (Phase 781).
BORDER_STYLE_OF = {"border-top-width": "border-top-style", "outline-width": "outline-style"}

#: Shorthands, the longhands they expand into, and the values they are asked with.
SHORTHANDS = {
    "margin": ("1px 2px 3px 4px", "7px", "1px 2px", "0"),
    "padding": ("1px 2px 3px 4px", "7px", "1px 2px", "0"),
    "border-width": ("1px 2px 3px 4px", "7px"),
    "border-style": ("solid dashed", "dotted"),
    "border-color": ("red green", "blue"),
    "border-radius": ("2px 4px", "3px"),
    "border": ("2px solid red", "medium none currentcolor", "1px dashed #123456"),
    "outline": ("2px dotted green", "1px solid red"),
    "background": ("red no-repeat", "#123456", "none"),
    "font": ("italic bold 12px/1.5 serif", "12px serif", "bold 20px/2 Arial"),
    "list-style": ("square inside", "none", "decimal outside"),
    "flex": ("1 1 auto", "none", "2"),
    "flex-flow": ("row wrap", "column"),
    "gap": ("2px 4px", "3px", "normal"),
    "overflow": ("hidden auto", "hidden", "clip visible"),
    "inset": ("1px 2px 3px 4px", "0", "auto"),
    "transition": ("opacity 1s", "all 0.5s ease-in", "none"),
    "place-items": ("center", "start end"),
    "text-decoration": ("underline dotted red", "none", "line-through"),
    "grid-template-columns": ("1fr 2fr", "repeat(2, 40px)", "none"),
    "grid-auto-flow": ("row", "column dense"),
}
SHORTHAND_LONGHANDS = {
    "margin": ("margin-top", "margin-right", "margin-bottom", "margin-left"),
    "padding": ("padding-top", "padding-right", "padding-bottom", "padding-left"),
    "border-width": ("border-top-width", "border-right-width", "border-bottom-width",
                     "border-left-width"),
    "border-style": ("border-top-style", "border-right-style", "border-bottom-style",
                     "border-left-style"),
    "border-color": ("border-top-color", "border-right-color", "border-bottom-color",
                     "border-left-color"),
    "border-radius": ("border-top-left-radius", "border-top-right-radius",
                      "border-bottom-right-radius", "border-bottom-left-radius"),
    "border": ("border-top-width", "border-right-width", "border-bottom-width",
               "border-left-width", "border-top-style", "border-top-color"),
    "outline": ("outline-width", "outline-style", "outline-color"),
    "background": ("background-color", "background-repeat"),
    "font": ("font-style", "font-weight", "font-size", "line-height", "font-family"),
    "list-style": ("list-style-type", "list-style-position"),
    "flex": ("flex-grow", "flex-shrink", "flex-basis"),
    "flex-flow": ("flex-direction", "flex-wrap"),
    "gap": ("row-gap", "column-gap"),
    "overflow": ("overflow-x", "overflow-y"),
    "inset": ("top", "right", "bottom", "left"),
    "transition": ("transition-property", "transition-duration"),
    "place-items": ("align-items", "justify-items"),
    "text-decoration": ("text-decoration-line", "text-decoration-style", "text-decoration-color"),
    "grid-template-columns": (),
    "grid-auto-flow": (),
}

#: The logical insets and margins, and the physical property each one computes.
LOGICAL_PROPS = {
    "margin-block-start": ("margin-top", LEN_PCT),
    "margin-inline-start": ("margin-left", LEN_PCT),
    "padding-block-end": ("padding-bottom", LEN_PCT),
    "padding-inline-start": ("padding-left", LEN_PCT),
    "inset-block-start": ("top", LEN_PCT),
    "inset-inline-end": ("right", LEN_PCT),
}

#: Properties a child inherits, asked of the child of a parent that sets one.
INHERITED_PROPS = ("color", "letter-spacing", "font-size", "visibility", "text-align",
                   "cursor", "direction", "quotes", "tab-size", "list-style-type",
                   "white-space", "hyphens", "text-transform", "border-collapse",
                   "word-spacing", "text-indent", "pointer-events")
INHERITED_VALUES = {"font-size": "20px", "tab-size": "3", "quotes": "'«' '»'",
                    "text-indent": "5%", "hyphens": "auto", "white-space": "pre",
                    "border-collapse": "collapse", "cursor": "pointer",
                    "direction": "rtl", "text-align": "center",
                    "text-transform": "uppercase", "list-style-type": "square",
                    "visibility": "hidden", "pointer-events": "none",
                    "word-spacing": "2px", "letter-spacing": "3px",
                    "color": "#123456"}

CANARY_PROP = "margin-top"
CANARY_ON = "7px"
CANARY_OFF = "0px"          # `margin-top`'s initial value, and what `*` gives


# --------------------------------------------------------------------------- #
# One case
# --------------------------------------------------------------------------- #

class Question:
    """One element of the page, its declaration, and the answers it is graded on.

    `html` is written with `{name}` where the element ids go, one marker per
    element however often the element is named (a `<style>` rule and the element
    it selects are one id); `ask` names, for each element, the properties to read
    back. The lane grades
    one `(case, element, property)` at a time, so every element carries its own
    declaration and no two questions share an id.
    """

    def __init__(self, html: str, ids: tuple[str, ...], ask: list[tuple[str, str]], doc: str,
                 alt: str = ""):
        self.html = html
        self.ids = ids
        self.ask = ask
        self.doc = doc
        #: A second declaration of the same property, for the mutation control.
        self.alt = alt


def _plain(prop: str, value: str, extra: str = "", alt: str = "") -> Question:
    return Question(f'<div id="{{e}}" style="{prop}: {value}{extra}"></div>', ("e",),
                    [("e", prop)], f"{prop}: {value}{extra}", alt)


def _questions(rng: random.Random) -> list[Question]:
    """The whole vocabulary, one question per declaration it holds."""
    out: list[Question] = []
    for table in (LEN_PROPS, SIZE_PROPS, KEYWORD_PROPS, NUMBER_PROPS, COLOR_PROPS):
        for prop, values in table.items():
            for other, value in zip(values[1:] + values[:1], values):
                out.append(_plain(prop, value, alt=other))
    for prop, values in BORDER_WIDTH_PROPS.items():
        style = BORDER_STYLE_OF[prop]
        for other, value in zip(values[1:] + values[:1], values):
            out.append(_plain(prop, value, f"; {style}: solid", other))
            out.append(_plain(prop, value, f"; {style}: none"))
    for name, values in SHORTHANDS.items():
        longhands = SHORTHAND_LONGHANDS[name]
        for value in values:
            ask = [("e", name)] + [("e", longhand) for longhand in longhands]
            out.append(Question(f'<div id="{{e}}" style="{name}: {value}"></div>', ("e",), ask,
                                f"{name}: {value}"))
    for name, values in LOGICAL_PROPS.items():
        partner, value_list = values
        for other, value in zip(value_list[1:] + value_list[:1], value_list):
            out.append(Question(f'<div id="{{e}}" style="{name}: {value}"></div>', ("e",),
                                [("e", name), ("e", partner)], f"{name}: {value}", other))
    # An inherited property, asked of a child as well as of the parent that sets
    # it: what the child reads is inherited and what the parent reads is its own.
    for prop in INHERITED_PROPS:
        value = INHERITED_VALUES[prop]
        out.append(Question(
            f'<div id="{{e}}" style="{prop}: {value}">'
            f'<span id="{{e-k}}" style="display: block">k</span></div>', ("e", "e-k"),
            [("e", prop), ("e-k", prop)], f"{prop}: {value} (inherited)"))
    # `all` resets every property it covers, and its value decides what to.
    for keyword in ("initial", "unset", "inherit"):
        out.append(Question(
            f'<style>#{{e}} {{ margin-top: 5px; color: #123456; display: flex }}</style>'
            f'<div id="{{e}}" style="all: {keyword}"></div>', ("e",),
            [("e", "margin-top"), ("e", "color"), ("e", "display")], f"all: {keyword}"))
    # `var()` is substituted before the value is computed.
    out.append(Question('<div id="{e}" style="--x: 7px; margin-top: var(--x)"></div>', ("e",),
                        [("e", "margin-top")], "var(--x) with --x: 7px"))
    out.append(Question('<div id="{e}" style="margin-top: var(--nope, 3px)"></div>', ("e",),
                        [("e", "margin-top")], "var(--nope, 3px)"))
    out.append(Question('<div id="{e}" style="--x: calc(2em + 1px); font-size: 10px; '
                        'margin-top: var(--x)"></div>', ("e",),
                        [("e", "margin-top")], "var(--x) with a calc() in it"))
    # The cascade: an id rule against a class rule, and `!important` against both.
    out.append(Question('<style>#{e} { margin-top: 7px } .q { margin-top: 3px }</style>'
                        '<div id="{e}" class="q"></div>', ("e",), [("e", "margin-top")],
                        "an id rule beats a class rule"))
    out.append(Question('<style>#{e} { margin-top: 7px } .q { margin-top: 3px !important }</style>'
                        '<div id="{e}" class="q"></div>', ("e",), [("e", "margin-top")],
                        "!important beats an id"))
    out.append(Question('<style>#{e} { margin-top: 7px !important }</style>'
                        '<div id="{e}" style="margin-top: 3px"></div>', ("e",),
                        [("e", "margin-top")], "!important beats the style attribute"))
    # A rule behind a query, and a value behind a feature test.
    out.append(Question('<style>@media (min-width: 1px) { #{e} { margin-top: 7px } }</style>'
                        '<div id="{e}"></div>', ("e",), [("e", "margin-top")],
                        "a rule in a matching @media"))
    out.append(Question('<style>@media (min-width: 100000px) { #{e} { margin-top: 7px } }</style>'
                        '<div id="{e}"></div>', ("e",), [("e", "margin-top")],
                        "a rule in a query that does not match"))
    out.append(Question('<style>@supports (display: grid) { #{e} { margin-top: 7px } }</style>'
                        '<div id="{e}"></div>', ("e",), [("e", "margin-top")],
                        "a rule in a matching @supports"))
    # The CSS-wide keywords, and `currentcolor`.
    for keyword in ("inherit", "initial", "unset"):
        out.append(Question(
            f'<div style="color: #123456; margin-top: 5px">'
            f'<div id="{{e}}" style="color: {keyword}"></div></div>', ("e",), [("e", "color")],
            f"color: {keyword}"))
    out.append(Question('<div id="{e}" style="color: #123456; border-top: 2px solid '
                        'currentcolor"></div>', ("e",), [("e", "border-top-color")],
                        "currentcolor in a border colour"))
    return out


def _assign_ids(question: Question, prefix: str) -> Question:
    ids = tuple(f"{prefix}-{name}" for name in question.ids)
    html = question.html
    for name in question.ids:
        html = html.replace("{" + name + "}", f"{prefix}-{name}")
        if "{" + name + "}" in html:
            raise SystemExit(f"a marker was left in {question.doc!r}: {html}")
    ask = [(f"{prefix}-{name}", prop) for name, prop in question.ask]
    return Question(html, ids, ask, question.doc)


def make_case(seed: int, index: int, size: int = 0) -> dict:
    """One page: `size` questions, two canaries, and the program that asks them."""
    rng = random.Random(f"{seed}:{index}")
    vocabulary = _questions(rng)
    wanted = size or rng.randint(6, 10)
    chosen = rng.sample(vocabulary, min(wanted, len(vocabulary)))
    html: list[str] = []
    ask: list[tuple[str, str]] = []
    docs: list[str] = []
    perturb = None
    # What each answer was asked about, so a report names the declaration beside
    # the two values it produced instead of leaving a reader to find it.
    decl: dict[str, str] = {}
    for number, question in enumerate(chosen):
        placed = _assign_ids(question, f"q{number}")
        html.append(placed.html)
        ask.extend(placed.ask)
        docs.append(placed.doc)
        for element, prop in placed.ask:
            decl[f"{element}:{prop}"] = placed.doc
        if number == 0 and question.alt:
            # The mutation control's page: one declaration of the first question,
            # moved to another value the same property accepts. The engine is shown
            # this page and the references the page as written, so every answer the
            # move changes is an answer the lane must name.
            moved = placed.html.replace(f"{question.doc.split(':', 1)[0]}: "
                                        f"{question.doc.split(': ', 1)[1].split(';')[0]}",
                                        f"{question.doc.split(':', 1)[0]}: {question.alt}", 1)
            if moved != placed.html:
                perturb = {"old": placed.html, "new": moved,
                           "asks": [[element, prop] for element, prop in placed.ask]}
    # The two canaries: one declaration every implementation must read, and one
    # element nobody declared anything about. A case where either of them is not
    # what it should be is refused rather than graded — an instrument that cannot
    # see the simplest value sees nothing.
    html.append(f'<div id="canary" style="{CANARY_PROP}: {CANARY_ON}"></div>')
    html.append('<div id="canary-off"></div>')
    ask.append(("canary", CANARY_PROP))
    ask.append(("canary-off", CANARY_PROP))
    decl["canary:margin-top"] = f"{CANARY_PROP}: {CANARY_ON}"
    decl["canary-off:margin-top"] = "nothing declares it"
    page = ("<!DOCTYPE html><html><head><title>computed style case</title></head><body>"
            + "".join(html) + "</body></html>")
    for element, _ in ask:
        if f'id="{element}"' not in page:
            raise SystemExit(f"{index}: {element} is asked about and is not on the page")
    lines = ["function OUT(s) { console.log(s); }"]
    for element, prop in ask:
        # One line per answer: `<element>:<property> | hits=<value>`, the shape the
        # reference runners already parse, so the two lanes share one transport.
        lines.append(f"OUT('{element}:{prop} | hits=' + "
                     f"String(getComputedStyle(document.getElementById('{element}'))"
                     f".getPropertyValue('{prop}')));")
    programme = "\n".join(lines) + "\n"
    return {"name": f"case-{index:04d}", "html": page, "code": programme,
            "asks": [[element, prop] for element, prop in ask], "docs": docs,
            "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int, size: int = 0) -> list[dict]:
    return [make_case(seed, i, size) for i in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="generate the computed-style differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="questions per case (0: six to ten)")
    parser.add_argument("--json", default="", help="write the cases as one JSON array")
    parser.add_argument("--case", type=int, default=0, help="print one case and stop")
    parser.add_argument("--show", action="store_true", help="print the page and the program")
    parser.add_argument("--vocabulary", action="store_true",
                        help="count the questions the vocabulary holds, by kind")
    args = parser.parse_args(argv)

    if args.vocabulary:
        questions = _questions(random.Random("vocabulary"))
        print(f"questions  {len(questions)}")
        by_kind: dict[str, int] = {}
        for question in questions:
            kind = question.doc.split(":", 1)[0]
            by_kind[kind] = by_kind.get(kind, 0) + 1
        print(f"properties {len(by_kind)}")
        print(f"answers    {sum(len(question.ask) for question in questions)} at most in one page")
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
    cases = make_cases(args.count, args.seed, args.size)
    payload = json.dumps(cases)
    if args.json:
        with open(args.json, "w", encoding="utf-8") as handle:
            handle.write(payload + "\n")
    else:
        print(payload)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
