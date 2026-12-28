"""The custom-properties differential's cases: what a `var()` gives back.

Phase 806 built a computed-style differential, and one of its eight causes was
`var()`: this engine answered the *text* a `var()` was written as, where the two
references substitute it. The row that cause opened (row 35,
`docs/tasks/806-var-is-answered-as-its-text.md`) says what its own next step is:

    The differential asks the first two only by accident — its `--x` is declared
    on the same element — so this row's first measurement should be a probe of
    the rest.

This is that probe, at the size of a lane. A `var()` is not a value: CSS
Variables 1 §3 makes it **substituted during value computation**, so no computed
value may hold one, and the questions are the places substitution has to happen
and the places it can go wrong:

- a custom property declared on the element, on a parent (inherited), in a rule,
  and in a `style` attribute;
- a value that resolves through two custom properties, a fallback, a fallback
  that holds a comma, a fallback that holds a `var()`, and an empty fallback;
- a `var()` in a shorthand (substitution is before the shorthand is decomposed)
  and inside a `calc()`;
- the custom property itself, read back both as the declaration has it
  (`getPropertyValue('--x')`, the token stream) and as the computed value (after
  substitution);
- what an invalid substitution does to the property that used it (it becomes
  `unset` at computed-value time, CSS Variables 1 §3.1), and a name that is
  undefined with no fallback.

Every question builds its own elements and its own `--` names, so no question
sees another's declarations, and every question is wrapped so a throw is an
answer rather than a lost case.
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

#: `V` is the one length the mutation control rewrites; every question that asks
#: what a substituted value is uses it, and no question mentions `9px`.
HELPERS = (
    "var V = '7px';",
    "var SEQ = 0;",
    "function mk(tag) { var d = document.createElement(tag || 'div');"
    " d.id = 'v' + (++SEQ); document.body.appendChild(d); return d; }",
    "function rule(text) { var s = document.createElement('style');"
    " s.textContent = text; document.head.appendChild(s); return s; }",
    "function comp(e, p) { return getComputedStyle(e).getPropertyValue(p); }",
    "function read(e, p) { return e.style.getPropertyValue(p); }",
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
)

READS: list[tuple[str, str]] = [
    # -- substitution on the element that declares it
    ("same-element", "var e = mk(); e.style.setProperty('--x', V);"
                     " e.style.setProperty('margin-top', 'var(--x)');"
                     " return comp(e, 'margin-top') + '|' + read(e, 'margin-top');"),
    ("two-properties", "var e = mk(); e.style.setProperty('--a', 'var(--b)');"
                       " e.style.setProperty('--b', V);"
                       " e.style.setProperty('margin-top', 'var(--a)');"
                       " return comp(e, 'margin-top') + '|' + comp(e, '--a');"),
    ("custom-read", "var e = mk(); e.style.setProperty('--x', V);"
                    " return read(e, '--x') + '|' + e.style.cssText;"),
    ("custom-computed", "var e = mk(); e.style.setProperty('--x', V);"
                        " return comp(e, '--x');"),
    # -- the fallback
    ("fallback", "var e = mk(); e.style.setProperty('margin-top',"
                 " 'var(--nope, 3px)'); return comp(e, 'margin-top');"),
    ("fallback-comma", "var e = mk(); e.style.setProperty('margin',"
                       " 'var(--nope, 1px 2px)');"
                       " return comp(e, 'margin-top') + '|' + comp(e, 'margin-right');"),
    ("fallback-var", "var e = mk(); e.style.setProperty('--b', V);"
                     " e.style.setProperty('margin-top', 'var(--nope, var(--b))');"
                     " return comp(e, 'margin-top');"),
    ("fallback-empty", "var e = mk(); e.style.setProperty('margin-top', 'var(--nope,)');"
                       " return comp(e, 'margin-top');"),
    # -- inheritance
    ("inherited", "var p = mk(), c = mk(); p.style.setProperty('--x', V);"
                  " p.appendChild(c); c.style.setProperty('margin-top', 'var(--x)');"
                  " return comp(c, 'margin-top') + '|' + comp(c, '--x');"),
    ("inherited-chain", "var p = mk(), c = mk(); p.style.setProperty('--a', 'var(--b)');"
                        " p.style.setProperty('--b', V); p.appendChild(c);"
                        " c.style.setProperty('margin-top', 'var(--a)');"
                        " return comp(c, 'margin-top') + '|' + comp(c, '--a');"),
    ("child-overrides", "var p = mk(), c = mk(); p.style.setProperty('--x', V);"
                        " p.appendChild(c); c.style.setProperty('--x', '2px');"
                        " c.style.setProperty('margin-top', 'var(--x)');"
                        " return comp(c, 'margin-top');"),
    # -- the doors a custom property can be written at
    ("in-a-rule", "var e = mk(); rule('#' + e.id + ' { --x: ' + V + ';"
                  " margin-top: var(--x) }');"
                  " return comp(e, 'margin-top') + '|' + comp(e, '--x');"),
    ("in-an-attribute", "var e = mk();"
                        " e.setAttribute('style', '--x: ' + V + '; margin-top: var(--x)');"
                        " return comp(e, 'margin-top') + '|' + e.getAttribute('style');"),
    ("removed", "var e = mk(); e.style.setProperty('--x', V);"
                " e.style.removeProperty('--x');"
                " e.style.setProperty('margin-top', 'var(--x, 2px)');"
                " return comp(e, 'margin-top') + '|' + read(e, '--x');"),
    ("empty-custom", "var e = mk(); e.style.setProperty('--x', '');"
                     " return '[' + read(e, '--x') + ']|' + e.style.cssText;"),
    # An empty custom property is a *value* (§2), so a reference to it
    # substitutes nothing and the property it was written into is invalid at
    # computed-value time: the fallback is for a name no declaration gives, and
    # an empty one is not that. Both references answer the parent's 12px. The
    # declaration comes from the `style` attribute, because CSSOM's `setProperty`
    # with an empty string *removes* the property instead.
    ("empty-inherited", "var p = mk(), c = mk(); p.setAttribute('style', 'font-size: 12px; --x:');"
                        " p.appendChild(c); c.style.setProperty('font-size', 'var(--x, 19px)');"
                        " return comp(c, 'font-size') + '|' + comp(c, '--x');"),
    # `unset` on a custom property is `inherit` (§2), so an empty value comes
    # through a child's `unset` still empty, and still is not a fallback.
    ("empty-unset", "var p = mk(), c = mk(); p.setAttribute('style', 'font-size: 12px; --x:');"
                    " p.appendChild(c); c.setAttribute('style', '--x: unset; font-size: var(--x, 19px)');"
                    " return comp(c, 'font-size') + '|' + comp(c, '--x');"),
    # `var(` is the *function token*, so the letters inside a longer token are not
    # a reference: `1var` is one dimension with the unit `var`, `xvar(` a function
    # of that name, and a string is one token. All three compute as written, as
    # both references do (the landing session's second trial).
    ("dimension-prefix", "var e = mk(); e.style.setProperty('--a', V);"
                         " e.style.setProperty('--x', '1var(--a)');"
                         " return comp(e, '--x') + '|' + read(e, '--x');"),
    ("ident-prefix", "var e = mk(); e.style.setProperty('--a', V);"
                     " e.style.setProperty('--x', 'xvar(--a)'); return comp(e, '--x');"),
    # A function's name is ASCII case-insensitive in CSS, so `VAR(--a)` is the
    # reference and `--A` is not the same name as `--a`.
    # `#var(--a)` is a hash token, not a reference, and a `calc()` that does not
    # parse stays as it was written: a custom property holds any token stream.
    ("hash-token", "var e = mk(); e.style.setProperty('--a', V);"
                   " e.style.setProperty('--x', '#var(--a)'); return comp(e, '--x');"),
    ("calc-dimension", "var e = mk(); e.style.setProperty('--a', V);"
                       " e.style.setProperty('--x', 'calc(1var(--a))'); return comp(e, '--x');"),
    # What an escape does to the name in front of the bracket, and to the name a
    # call gives (CSS Syntax 3 §4.3.4, §4.3.7, §4.3.8; finding 1514's open cause).
    # The substitution scanner used to find a reference by the substring `var(`, so
    # an escape that spells the name was no reference and the name inside a longer
    # token was one. Now it is one scan at both doors, and these four shapes are it:
    # `\76 ar(--a)` is `var(--a)` and substitutes, the `\79` a call names is `--y`,
    # `foo\2d var(--a)` is the function `foo-var` and substitutes nothing, and
    # `V\41R(--a)` is `VAR(--a)`, which is the same reference in another case.
    ("escaped-function-name", "var e = mk(); e.style.setProperty('--a', V);"
                             " e.style.setProperty('--x', '\\\\76 ar(--a)');"
                             " e.style.setProperty('margin-top', 'var(--x)');"
                             " return comp(e, 'margin-top') + '|' + comp(e, '--x');"),
    # The declaration comes from a `style` attribute and not from `setProperty`,
    # because the two doors take the name differently on purpose: the attribute is
    # parsed, so `--\\79: 7px` declares `--y`, while `setProperty('--\\79', '7px')` is
    # a name a script handed the object and both references keep it as written.
    ("decoded-argument", "var e = mk(); e.setAttribute('style', '--\\\\79: ' + V);"
                        " e.style.setProperty('--x', 'var(--\\\\79)');"
                        " e.style.setProperty('margin-top', 'var(--x)');"
                        " return comp(e, 'margin-top') + '|' + comp(e, '--x');"),
    ("escape-is-hyphen", "var e = mk(); e.style.setProperty('--a', V);"
                        " e.style.setProperty('--x', 'foo\\\\2d var(--a)');"
                        " e.style.setProperty('margin-top', 'var(--x)');"
                        " return comp(e, 'margin-top') + '|' + comp(e, '--x');"),
    ("escaped-and-cased", "var e = mk(); e.style.setProperty('--a', V);"
                         " e.style.setProperty('--x', 'V\\\\41R(--a)');"
                         " return comp(e, '--x');"),
    # An empty call written as an escape is still the call whose argument list does
    # not parse, so the declaration is refused at the compute door too; and an
    # at-keyword is not a function name, whatever letters it carries.
    ("escaped-empty-call", "var e = mk(); e.style.setProperty('--x', '\\\\76 ar()');"
                          " e.style.setProperty('margin-top', 'var(--x)');"
                          " return comp(e, 'margin-top') + '|' + read(e, '--x');"),
    ("at-keyword-property", "var e = mk(); e.style.setProperty('--a', V);"
                           " e.style.setProperty('margin-top', '@var(--a)');"
                           " return comp(e, 'margin-top') + '|' + read(e, 'margin-top');"),
    # A substituted token list is spliced, and tokens do not merge: written back
    # into a custom property the references keep them apart with a comment
    # (`7px/**/px`), and in a value that is parsed the declaration is invalid.
    ("paste-token", "var e = mk(); e.style.setProperty('--a', V);"
                    " e.style.setProperty('--x', 'var(--a)px'); return comp(e, '--x');"),
    ("paste-twice", "var e = mk(); e.style.setProperty('--a', V);"
                    " e.style.setProperty('--b', '2px');"
                    " e.style.setProperty('--x', 'var(--a)var(--b)'); return comp(e, '--x');"),
    ("paste-in-a-calc", "var e = mk(); e.style.setProperty('--a', '1');"
                        " e.style.setProperty('font-size', 'calc(1px + var(--a)px)');"
                        " return comp(e, 'font-size');"),
    # A substitution that gives nothing leaves the tokens around it where they
    # were: the space written between two references is part of the stream
    # (`1 `, and one space between two empty ones), and what a substitution
    # brings is a token of its own -- `%` stays apart from a name and joins a
    # number, and a `+` before a number is no number.
    ("empty-leaves-a-space", "var e = mk(); e.setAttribute('style', '--a: ; --x: 1 var(--a)');"
                             " return comp(e, '--x');"),
    ("two-empties-keep-a-space", "var e = mk();"
                                 " e.setAttribute('style', '--a: ; --x: var(--a) var(--a)');"
                                 " return comp(e, '--x');"),
    ("percent-after-a-name", "var e = mk(); e.style.setProperty('--a', 'e3');"
                             " e.style.setProperty('--x', 'var(--a)%'); return comp(e, '--x');"),
    ("percent-after-a-number", "var e = mk(); e.style.setProperty('--a', '10');"
                               " e.style.setProperty('--x', 'var(--a)%'); return comp(e, '--x');"),
    ("sign-before-a-number", "var e = mk(); e.style.setProperty('--a', '+');"
                             " e.style.setProperty('--b', '2px');"
                             " e.style.setProperty('margin-left', 'var(--a)var(--b)');"
                             " return comp(e, 'margin-left');"),
    ("sign-in-a-calc", "var e = mk(); e.style.setProperty('--a', V + '3px');"
                       " e.style.setProperty('margin-left', 'calc(1px +var(--a))');"
                       " return comp(e, 'margin-left');"),
    # A cycle is invalid at computed-value time for every property in it, and
    # that is not the same as an empty one: `--a: var(--b, 1px); --b: var(--a,
    # 2px)` gives nothing for both, and a reference *to* a cyclic name is the
    # guaranteed-invalid value, which is what a fallback is for. An empty
    # fallback is a value like any other, so `var(--z,)` sets `--x` to nothing.
    ("empty-fallback-value", "var e = mk(); e.setAttribute('style', '--x: var(--z,); --y: a var(--x) b');"
                             " return comp(e, '--y');"),
    ("cycle-with-fallbacks", "var e = mk(); e.setAttribute('style', '--a: var(--b, 1px); --b: var(--a, 2px)');"
                             " return comp(e, '--a') + '|' + comp(e, '--b');"),
    ("cycle-fallback-used", "var e = mk(); e.setAttribute('style', '--a: var(--a); margin-left: var(--a, 4px)');"
                            " return comp(e, 'margin-left') + '|' + comp(e, '--a');"),
    ("minus-after-a-substitution", "var e = mk(); e.setAttribute('style', '--a: 5px;"
                                   " margin-left: calc(var(--a)- 1px)'); return comp(e, 'margin-left');"),
    # A substitution that grows past what the browser will hold is invalid at
    # computed-value time, and the reader has to stop while it builds rather than
    # after: fifty short declarations that each name the one before it twice are
    # 2^n characters at n levels (Chromium 158 holds 2,097,151 and refuses
    # 2,097,152). Asked as a length, so the page stays small.
    # A chain four deep, where both references answer: the text doubles and the
    # tokens keep their space, so the value is 63 characters (4 * 2^4 - 1).
    ("doublings-under-the-limit", "var e = mk(); var css = '--a0: 1px;';"
                                  " for (var i = 1; i <= 4; i++) css += '--a' + i + ': var(--a' + (i - 1) + ')"
                                  " var(--a' + (i - 1) + ');';"
                                  " css += '--r: var(--a4)'; e.setAttribute('style', css);"
                                  " return String(comp(e, '--r').length);"),
    ("doublings-past-the-limit", "var e = mk(); var css = '--a0: 1px;';"
                                 " for (var i = 1; i <= 24; i++) css += '--a' + i + ': var(--a' + (i - 1) + ')"
                                 " var(--a' + (i - 1) + ');';"
                                 " css += '--r: var(--a24); margin-left: 9px; margin-left: var(--a24)';"
                                 " e.setAttribute('style', css);"
                                 " return String(comp(e, '--r').length) + '|' + comp(e, 'margin-left');"),
    ("upper-var", "var e = mk(); e.style.setProperty('--a', V);"
                  " e.style.setProperty('--x', 'VAR(--a)'); return comp(e, '--x');"),
    ("upper-name", "var e = mk(); e.style.setProperty('--a', V);"
                   " e.style.setProperty('--x', 'var(--A)'); return comp(e, '--x');"),
    ("quoted-var", "var e = mk(); e.style.setProperty('--a', V);"
                   " e.style.setProperty('--x', '\"var(--a)\"'); return comp(e, '--x');"),
    # An empty custom property inside a `calc()` leaves the operator with no
    # operand — `calc( + 1px)` — and the value is invalid, not smaller. Read on an
    # inherited property (the parent's 16px) and one that is not (0px).
    ("empty-in-a-calc", "var e = mk(); e.setAttribute('style', '--a: ; font-size: calc(var(--a, 1px) + 1px)');"
                        " return comp(e, 'font-size') + '|' + comp(e, '--a');"),
    ("empty-in-a-calc-margin", "var e = mk(); e.setAttribute('style', '--a:; margin-top: calc(var(--a, 1px) + 1px)');"
                               " return comp(e, 'margin-top');"),
    ("case-sensitive", "var e = mk(); e.style.setProperty('--x', '1px');"
                       " e.style.setProperty('--X', V);"
                       " e.style.setProperty('margin-top', 'var(--X)');"
                       " e.style.setProperty('margin-bottom', 'var(--x)');"
                       " return comp(e, 'margin-top') + '|' + comp(e, 'margin-bottom');"),
    # -- substitution before the shorthand is taken apart
    ("in-a-shorthand", "var e = mk(); e.style.setProperty('--m', '1px 2px');"
                       " e.style.setProperty('margin', 'var(--m)');"
                       " return comp(e, 'margin-top') + '|' + comp(e, 'margin-right')"
                       " + '|' + read(e, 'margin');"),
    ("in-a-font", "var e = mk(); e.style.setProperty('--f', 'italic 12px/1.5 serif');"
                  " e.style.setProperty('font', 'var(--f)');"
                  " return comp(e, 'font-style') + '|' + comp(e, 'font-size')"
                  " + '|' + comp(e, 'line-height');"),
    ("in-a-calc", "var e = mk(); e.style.setProperty('--x', '5px');"
                  " e.style.setProperty('width', 'calc(var(--x) * 2)');"
                  " return comp(e, 'width');"),
    # -- what an invalid substitution does to the property that used it
    ("invalid-value", "var e = mk(); e.style.setProperty('--x', '10');"
                      " e.style.setProperty('margin-top', 'var(--x)');"
                      " return comp(e, 'margin-top');"),
    ("undefined-no-fallback", "var e = mk();"
                              " e.style.setProperty('margin-top', 'var(--nope)');"
                              " return comp(e, 'margin-top');"),
    ("cycle", "var e = mk(); e.style.setProperty('--a', 'var(--b)');"
              " e.style.setProperty('--b', 'var(--a)');"
              " e.style.setProperty('margin-top', 'var(--a, 4px)');"
              " return comp(e, 'margin-top');"),
    ("unsettled-important", "var e = mk(); e.style.setProperty('--x', V, 'important');"
                            " e.style.setProperty('margin-top', 'var(--x)', 'important');"
                            " return comp(e, 'margin-top')"
                            " + '|' + e.style.getPropertyPriority('margin-top');"),
]

#: A question about a value a page cannot write is not a question about a `var()`;
#: these are the two answers that must never be graded as agreement when both
#: references throw, which the shared grading calls "vacuous".
ERRORS: list[tuple[str, str]] = []


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for name, body in READS:
        entries.append({"group": "read", "kind": "read", "text": name, "body": body})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    rng = random.Random(f"vars:{seed}:{index}")
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('vr:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["vr", f"read:{name}"])
        decl[f"vr:read:{name}"] = name
    for name, body in ERRORS:
        lines.append(f"OUT('vr:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["vr", f"err:{name}"])
        decl[f"vr:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>vars case</title></head><body>"
            '<div id="host"></div>' + CANARY_HTML + "</body></html>")
    code = "\n".join(lines) + "\n"

    # The mutation control's move: the one length every substitution question
    # hands to a custom property becomes a different length, and only the answers
    # that read it may move.
    perturb = None
    old, new = "var V = '7px';", "var V = '9px';"
    if code.count(old) == 1:
        perturb = {"field": "code", "old": old, "new": new,
                   "asks": [[element, key] for element, key in asks if element == "vr"]}

    return {"name": f"case-{index:04d}", "html": html, "code": code,
            "asks": asks, "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the custom-properties differential's cases")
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
