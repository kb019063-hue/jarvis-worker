"""The corpus of the declaration-API differential: what a script writes, and what reads back.

Phase 806's differential asks what a declaration *in a page* computes to. This
asks the other object CSSOM puts in front of a script: `element.style`, a
`CSSStyleDeclaration` with its own methods and its own serialisation. One case
is a page of elements and a script of operations on their styles; the same page
and the same script go to this engine, to jsdom's cssstyle and to Blink, and an
answer is graded only where the two references agree.

An operation is self-contained — its own element, its own writes, its own
questions — so one operation cannot make another's answer depend on it, and a
case is a handful of independent operations rather than a sequence whose meaning
is in the order. What an ordered sequence does is a real question and it is not
this one: `cssText` after a shorthand and a removal is asked inside a single
operation, where the order is visible in one place.

    python3 tools/computed/style_api.py --vocabulary
    python3 tools/computed/style_api.py --case 3 --show
"""

from __future__ import annotations

import argparse
import json
import random

#: What the two references must both read on a page with nothing on it.
CANARY = (("canary", "margin-top", "7px"),
          ("canary-off", "length", "0"),
          ("canary-off", "cssText", ""))

#: Properties with a value each, for the operations that only need one.
PROPERTIES = {
    "margin-top": ("7px", "0", "2em", "auto", "-4px"),
    "padding-left": ("4px", "0", "1in"),
    "color": ("red", "#123456", "rgb(1 2 3 / 50%)"),
    "width": ("40px", "auto", "content"),
    "opacity": ("0.5", ".5", "1"),
    "z-index": ("3", "auto", "-1"),
    "display": ("flex", "inline-block", "none"),
    "background-color": ("red", "transparent"),
    "border-top-width": ("7px", "thin"),
    "letter-spacing": ("2px", "normal"),
    "font-weight": ("bold", "700"),
    "text-align": ("center", "justify"),
}

#: The shorthand operations, and the longhand each is read through.
SHORTHANDS = {
    "margin": ("1px 2px", "margin-top"),
    "padding": ("4px 8px 2px", "padding-left"),
    "border": ("2px solid red", "border-top-width"),
    "background": ("red no-repeat", "background-color"),
    "font": ("italic 12px serif", "font-style"),
    "flex": ("1 1 auto", "flex-grow"),
    "gap": ("2px 4px", "row-gap"),
    "inset": ("1px 2px", "top"),
    "overflow": ("hidden auto", "overflow-x"),
    "text-decoration": ("underline dotted red", "text-decoration-line"),
}

#: camelCase accessors, and the property each writes.
CAMEL = {
    ("marginLeft", "margin-left"): ("3px", "auto"),
    ("backgroundColor", "background-color"): ("blue", "red"),
    ("borderTopWidth", "border-top-width"): ("2px", "thin"),
    ("fontStyle", "font-style"): ("italic", "normal"),
    ("zIndex", "z-index"): ("4", "auto"),
    ("cssFloat", "float"): ("left", "right"),
    ("cssText", "cssText"): ("", ""),      # not used: see the cssText operations
}

#: What a `setProperty` priority argument may be.
PRIORITIES = ("important", "IMPORTANT", "nonsense", "")

#: Values no property takes, to see what a refused value leaves behind.
INVALID = ("nonsense", "7px 7px", "calc(", "-1px", "url(")

#: Values whose semicolon sits inside a `var()` call, and calls that name nothing
#: to substitute. CSS Variables 1 §3 makes either one the end of a value rather
#: than a fallback written inside it, so no declaration comes of it: which is
#: what jsdom 31.0.0 and Chromium 158.0.0 answer here, where the engine used to
#: store the text verbatim (docs/findings/1514-a-var-argument-list-was-stored-verbatim.md).
#:
#: `func(a; b)`, `{a; b}` and `var(--a,)` are the controls: a plain function, a
#: block and an empty fallback all keep the semicolon, because none of them is a
#: variable's argument list. `red; blue`, `red !important` and `a} b` are the
#: value door's own rules — the same text in a declaration list is two
#: declarations, and both references keep them.
VARIABLES = (
    "var(--y, 1px; 2px)", "calc(var(a; b))", "url(var(a;b))", "var(a;b",
    "VAR(a; b)", "Var(a;b)", "func(a; b)", "{a; b}", "var(--a,)",
    "()", "url(x);", "var()", "var(,)", "[var()]", "var( )",
    "red; blue", "red !important", "a} b; color: red", "{a}; color: red",
    # What an escape does to the name before a bracket (CSS Syntax 3 §4.3.4): the
    # value is written into a JS string literal by `_op`, so the doubled backslash
    # here is the one backslash the page ends up handing CSS. `a\\var()` is the
    # function `avar` and `foo\\2d var()` is `foo-var`, neither a variable, while
    # `\\76 ar(a; b)` really is `var(a; b)` — and the second space of
    # `foo\\2d  var()` is the boundary the hex escape did not take.
    # `foo\\2d var()` is in since Phase 1555. It was held back by the half of the
    # cause finding 1514 left open: the declaration was always written as both
    # references write it, and what answered nothing was the `computed` question,
    # because the substitution scanner found the variable by the substring `var(`
    # and so read the name `var` after the whitespace a hex escape took. The
    # scanner reads the function token now, and the four values after the first
    # four are what that answers at this door. `var` inside a longer token is not a
    # reference: `1var(--y)` is one dimension with the unit `var`, `#var(--y)` a
    # hash and `@var(--y)` an at-keyword, and none of the three opened a function
    # block, so the `;` after one ends the declaration; both references refuse them
    # at a regular property and keep them at a custom one, which is the difference
    # between this door and the parser's. A spelling that is a reference *because*
    # of an escape (`\\76 ar(--y)`, `var(--\\79)`) is asked at the parse door in
    # `declarations.py` instead: at this door the two references write the
    # declaration back with the escape as the page wrote it and this engine writes
    # the character it stands for, which is a rule of the serialiser and not of the
    # scanner, and finding 1514 is not about it.
    "a\\\\var()", "a\\\\var(--y; 1px)", "\\\\76 ar(a; b)", "foo\\\\2d  var()",
    "foo\\\\2d var()", "1var(--y)", "#var(--y)", "@var(--y)",
)

#: Whole `cssText` assignments.
CSS_TEXTS = (
    "padding-left: 4px; color: blue",
    "color: red !important; margin-top: 7px",
    "margin-top: 7px; margin-top: 9px",
    "color: red; nonsense: 3; width: 40px",
    "margin: 1px 2px; color: blue",
    "",
)

#: Unknown and vendor properties: what a declaration list does with them.
UNKNOWN = ("foo", "-moz-appearance", "-webkit-box-shadow", "floaty", "--x")


def _op(name: str, html: str, js: list[str], asks: list[tuple[str, str]], doc: str,
        swap: tuple[str, str] = ("", "")) -> dict:
    """One operation: the element it needs, the lines it runs, the answers it asks.

    `swap` is the mutation control's text: a literal in `js` and a second value
    the same property takes in its place, so a perturbed page differs from the
    written one in one place a reader can point at. It is empty when the
    operation writes a value with no second one to write (`cssText` of a whole
    declaration list, an empty value, an unknown property).
    """
    return {"kind": name, "html": html, "js": js, "asks": asks, "doc": doc, "swap": swap}


def _plain(prop: str, value: str, alt: str = "") -> dict:
    """`setProperty` then read the property, the serialisation and the count."""
    return _op("set-read", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '{value}');"],
               [("value", f"s.getPropertyValue('{prop}')"),
                ("cssText", "s.cssText"),
                ("length", "s.length"),
                ("computed", f"getComputedStyle(document.getElementById('{{el}}'))"
                             f".getPropertyValue('{prop}')")],
               f"{prop}: {value} through setProperty",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _priority(prop: str, value: str, priority: str, alt: str = "") -> dict:
    return _op("priority", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '{value}', '{priority}');"],
               [("value", f"s.getPropertyValue('{prop}')"),
                ("priority", f"s.getPropertyPriority('{prop}')"),
                ("cssText", "s.cssText")],
               f"{prop}: {value} !{priority} through setProperty's third argument",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _camel(camel: str, prop: str, value: str, alt: str = "") -> dict:
    return _op("camel", '<div id="{el}"></div>',
               [f"s.{camel} = '{value}';"],
               [("value", f"s.getPropertyValue('{prop}')"),
                ("camel", f"s.{camel}"),
                ("computed", f"getComputedStyle(document.getElementById('{{el}}'))"
                             f".getPropertyValue('{prop}')")],
               f"style.{camel} = {value}",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _remove(prop: str, value: str, alt: str = "") -> dict:
    return _op("remove", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '{value}');",
                f"var dropped = s.removeProperty('{prop}');"],
               [("dropped", "dropped"),
                ("value", f"s.getPropertyValue('{prop}')"),
                ("length", "s.length"),
                ("cssText", "s.cssText")],
               f"{prop}: {value}, then removeProperty",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _css_text(text: str, prop: str) -> dict:
    return _op("css-text", '<div id="{el}"></div>',
               [f"s.cssText = '{text}';"],
               [("cssText", "s.cssText"),
                ("length", "s.length"),
                ("first", "s.item(0)"),
                ("last", "s.item(s.length - 1)"),
                ("value", f"s.getPropertyValue('{prop}')"),
                ("computed", f"getComputedStyle(document.getElementById('{{el}}'))"
                             f".getPropertyValue('{prop}')")],
               f"cssText = {text!r}")


def _shorthand(name: str, value: str, longhand: str) -> dict:
    return _op("shorthand", '<div id="{el}"></div>',
               [f"s.setProperty('{name}', '{value}');"],
               [("shorthand", f"s.getPropertyValue('{name}')"),
                ("longhand", f"s.getPropertyValue('{longhand}')"),
                ("length", "s.length"),
                ("cssText", "s.cssText")],
               f"{name}: {value} through setProperty")


def _longhand_then_shorthand(name: str, longhand: str, value: str, alt: str = "") -> dict:
    return _op("longhand-shorthand", '<div id="{el}"></div>',
               [f"s.setProperty('{longhand}', '{value}');"],
               [("longhand", f"s.getPropertyValue('{longhand}')"),
                ("shorthand", f"s.getPropertyValue('{name}')"),
                ("cssText", "s.cssText")],
               f"{longhand}: {value}, read back as {name}",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _override(prop: str, first: str, second: str, alt: str = "") -> dict:
    return _op("override", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '{first}');",
                f"s.setProperty('{prop}', '{second}');"],
               [("value", f"s.getPropertyValue('{prop}')"),
                ("length", "s.length"),
                ("first", "s.item(0)"),
                ("cssText", "s.cssText")],
               f"{prop}: {first}, then {second}",
               (f"'{second}'", f"'{alt}'") if alt and alt not in (second, first) else ("", ""))


def _bracketed(prop: str, value: str) -> dict:
    """`setProperty('7px', 'margin-top')`: the arguments the wrong way round."""
    return _op("reversed", '<div id="{el}"></div>',
               [f"s.setProperty('{value}', '{prop}');"],
               [("length", "s.length"), ("cssText", "s.cssText")],
               f"setProperty({value!r}, {prop!r}): the arguments reversed")


def _attribute(prop: str, value: str, alt: str = "") -> dict:
    return _op("attribute", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '{value}');"],
               [("attribute", "document.getElementById('{el}').getAttribute('style')"),
                ("cssText", "s.cssText")],
               f"the style attribute after {prop}: {value}",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _preexisting(prop: str, value: str, text: str, alt: str = "") -> dict:
    return _op("preexisting", f'<div id="{{el}}" style="{text}"></div>',
               [f"s.setProperty('{prop}', '{value}');"],
               [("cssText", "s.cssText"),
                ("length", "s.length"),
                ("value", f"s.getPropertyValue('{prop}')"),
                ("first", "s.item(0)")],
               f"style={text!r} then {prop}: {value}",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _important_removed(prop: str, value: str, alt: str = "") -> dict:
    return _op("important-removed", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '{value}', 'important');",
                f"s.removeProperty('{prop}');"],
               [("priority", f"s.getPropertyPriority('{prop}')"),
                ("value", f"s.getPropertyValue('{prop}')"),
                ("cssText", "s.cssText"),
                ("length", "s.length")],
               f"{prop}: {value} !important, then removed",
               (f"'{value}'", f"'{alt}'") if alt and alt != value else ("", ""))


def _empty(prop: str) -> dict:
    return _op("empty", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '7px');",
                f"s.setProperty('{prop}', '');"],
               [("value", f"s.getPropertyValue('{prop}')"),
                ("length", "s.length"),
                ("cssText", "s.cssText")],
               f"{prop} set, then set to the empty string")


def _unknown(prop: str) -> dict:
    return _op("unknown", '<div id="{el}"></div>',
               [f"s.setProperty('{prop}', '7px');"],
               [("value", f"s.getPropertyValue('{prop}')"),
                ("length", "s.length"),
                ("cssText", "s.cssText")],
               f"setProperty({prop!r}, '7px')")


def _alt(values: tuple[str, ...]) -> str:
    """The second value this property takes, for the mutation control to write."""
    for candidate in values[1:] + values[:1]:
        if candidate != values[0]:
            return candidate
    return ""


def vocabulary() -> list[dict]:
    """Every operation the corpus holds, with no element ids in it yet."""
    out: list[dict] = []
    for prop, values in PROPERTIES.items():
        for other, value in zip(values[1:] + values[:1], values):
            out.append(_plain(prop, value, other))
    for prop, values in PROPERTIES.items():
        for priority in PRIORITIES:
            out.append(_priority(prop, values[0], priority, _alt(values)))
    for (camel, prop), values in CAMEL.items():
        if prop == "cssText":
            continue
        out.append(_camel(camel, prop, values[0], _alt(values)))
    for prop, values in PROPERTIES.items():
        out.append(_remove(prop, values[0], _alt(values)))
        out.append(_override(prop, values[0], values[-1], _alt(values)))
        out.append(_bracketed(prop, values[0]))
        out.append(_attribute(prop, values[0], _alt(values)))
        out.append(_preexisting(prop, values[0], f"color: red; {prop}: {values[1]}", _alt(values)))
        out.append(_important_removed(prop, values[0], _alt(values)))
        out.append(_empty(prop))
    for name, (value, longhand) in SHORTHANDS.items():
        out.append(_shorthand(name, value, longhand))
        out.append(_longhand_then_shorthand(name, longhand, value, "0"))
    for text in CSS_TEXTS:
        prop = "color" if "color" in text else "margin-top"
        out.append(_css_text(text, prop))
    for prop in UNKNOWN:
        out.append(_unknown(prop))
    for value in INVALID:
        out.append(_plain("width", value))
        out.append(_plain("margin-top", value))
    # The value door, on both kinds of property name: a custom one keeps what it
    # is handed and an ordinary one has to take the value, and both references
    # refuse these before either of those questions is asked.
    for value in VARIABLES:
        out.append(_plain("--x", value, "var(--a)"))
        out.append(_plain("margin-top", value, "7px"))
        out.append(_camel("marginTop", "margin-top", value, "7px"))
    return out


def _placed(op: dict, index: int) -> dict:
    """The operation with its own element: `q<index>`, and no marker left in it."""
    element = f"q{index}"
    return {"kind": op["kind"], "element": element,
            "html": op["html"].replace("{el}", element),
            "js": [line.replace("{el}", element) for line in op["js"]],
            "asks": [(suffix, expr.replace("{el}", element)) for suffix, expr in op["asks"]],
            "doc": op["doc"],
            "swap": tuple(text.replace("{el}", element) for text in op["swap"])}


def make_case(seed: int, index: int, size: int = 0) -> dict:
    """One page of operations, and the script that performs and reads them."""
    rng = random.Random(f"{seed}:{index}")
    pool = vocabulary()
    wanted = size or rng.randint(4, 7)
    chosen = rng.sample(pool, min(wanted, len(pool)))
    placed = [_placed(op, number) for number, op in enumerate(chosen)]
    html = [op["html"] for op in placed]
    html.append(f'<div id="canary" style="margin-top: 7px"></div>')
    html.append('<div id="canary-off"></div>')
    lines = ["function OUT(s) { console.log(s); }"]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for op in placed:
        element = op["element"]
        lines.append(f"var s = document.getElementById('{element}').style;")
        lines.extend(op["js"])
        for suffix, expr in op["asks"]:
            lines.append(f"OUT('{element}:{suffix} | hits=' + String({expr}));")
            asks.append([element, suffix])
            decl[f"{element}:{suffix}"] = op["doc"]
    lines.append("OUT('canary:margin-top | hits=' + String("
                 "document.getElementById('canary').style.getPropertyValue('margin-top')));")
    lines.append("OUT('canary-off:length | hits=' + String("
                 "document.getElementById('canary-off').style.length));")
    lines.append("OUT('canary-off:cssText | hits=' + String("
                 "document.getElementById('canary-off').style.cssText));")
    for element, prop, _ in CANARY:
        asks.append([element, prop])
        decl[f"{element}:{prop}"] = "the canary"
    page = ("<!DOCTYPE html><html><head><title>declaration API case</title></head><body>"
            + "".join(html) + "</body></html>")
    programme = "\n".join(lines) + "\n"
    # The mutation control's script: one operation's written value moved to
    # another value its property takes, on the page the engine sees only. The
    # line is replaced whole and has to be on the page once, or the case is not
    # perturbed at all: a replacement that lands twice moves two questions and
    # the control can no longer say which answer it caused.
    perturb = None
    for op in placed:
        old, new = op["swap"]
        if not old:
            continue
        line = next((line for line in op["js"] if old in line), "")
        if not line or programme.count(line) != 1 or line.count(old) != 1:
            continue
        perturb = {"field": "code", "old": line, "new": line.replace(old, new, 1),
                   "asks": [[op["element"], suffix] for suffix, _ in op["asks"]]}
        break
    if perturb is None:
        # No operation wrote a value with a second one to write: the control moves
        # the canary's own declaration instead, which is still a value on the page
        # the engine sees and no value on the page the references see.
        perturb = {"field": "html",
                   "old": '<div id="canary" style="margin-top: 7px"></div>',
                   "new": '<div id="canary" style="margin-top: 9px"></div>',
                   "asks": [["canary", "margin-top"]]}
    return {"name": f"case-{index:04d}", "html": page, "code": programme,
            "asks": asks, "decl": decl, "ops": [op["doc"] for op in placed],
            "perturb": perturb}


def make_cases(count: int, seed: int, size: int = 0) -> list[dict]:
    return [make_case(seed, i, size) for i in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the declaration-API differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="operations per case (0: four to seven)")
    parser.add_argument("--case", type=int, default=0)
    parser.add_argument("--show", action="store_true")
    parser.add_argument("--vocabulary", action="store_true")
    args = parser.parse_args(argv)
    if args.vocabulary:
        ops = vocabulary()
        kinds: dict[str, int] = {}
        for op in ops:
            kinds[op["kind"]] = kinds.get(op["kind"], 0) + 1
        print(f"operations {len(ops)}")
        print(f"kinds      {len(kinds)}: " + ", ".join(f"{k} {v}" for k, v in sorted(kinds.items())))
        print(f"answers    {sum(len(op['asks']) for op in ops)} in the whole vocabulary")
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
