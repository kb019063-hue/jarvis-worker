#!/usr/bin/env python3
"""Cases for the selector differential: a tree, a grammar, and one program.

Nothing here is an expectation. Each case is an HTML tree, a list of selectors
drawn from the Selectors 4 grammar, and one program that asks four questions of
each selector — which elements `document.querySelectorAll` returns, which of the
elements answer true to `matches()`, what `closest()` finds from each, and which
elements the *cascade* marks with it. The fourth question is asked because this
engine has two selector implementations: `SelectorList::matches` for scripts and
`StyleResolver::match_selector_impl` for the cascade, which share only a
specificity call and the `:not()`/`:is()`/`:has()` argument match. The program is
the *same text* in every engine, so an answer is whatever a correct implementation
gives, and the only judgement in the oracle is "do they agree".

The cascade is asked without asking it to say anything: each selector gets a rule
that sets one property no other rule of this case touches, and the program reads
that property back. One property per selector, so no two rules compete for an
element and the answer for each selector is separately visible; and a `*` rule
that zeroes the whole pool first, so an element that nothing marked reads `0px`
rather than inheriting a mark from its parent. `MARKER_POOL` says how the
properties were chosen.
That is the shape of `make diff-strings` and `make diff-xml` applied to the
selector engine: no recorded output, no fixture to tune, nothing to re-record
when a behaviour changes, and no way to pass by agreeing with a guess.

The trees are made of tags whose parsing is not in question — `div`, `span`,
`section`, `em`, `a`, each explicitly closed, nothing that a parser
may complete, imply or reparent — because a differential of *selectors* must not
be a differential of *parsers* wearing a hat. `diff_selectors.py` asserts the
document order of ids agrees across the engines before it compares a single
selector answer, and a case where it does not is refused rather than graded.

Usage
-----
    python3 tools/selectors/gen_cases.py --count 400 --seed 1
    python3 tools/selectors/gen_cases.py --case 7 --show
    python3 tools/selectors/gen_cases.py --count 400 --json /tmp/cases.json

Determinism is the point: the case set is a function of `--seed` and the count,
so CI and a sandbox ask the same 400 questions without a corpus file to keep
in step. The generator is the corpus, and the seed is what pins it.
"""

from __future__ import annotations

import argparse
import json
import random

# Tags the three parsers agree on and that may each be a parent or a leaf of
# anything else. No `table` (implied `tbody`), no `p` (an open `p` closes when
# the next block starts), no list item (it belongs to a list, and a tree that
# must not put a `div` inside a `ul` is a tree that needs its own test), no form
# controls and no void elements: a differential of selectors should not be a
# differential of parsers wearing a hat.
TAGS = ("div", "span", "section", "em", "a")

# The class pool is small on purpose: with six names over a dozen elements, the
# combinations a selector can pick out are dense, and `div.a.b` failing is
# easier to read than a random word failing.
CLASSES = ("alpha", "beta", "gamma", "delta", "big", "odd")

ATTRS = (
    ('data-kind', ("box", "line", "gap")),
    ('type', ("text", "hidden", "button")),
    ('lang', ("en", "fr", "EN")),
    ('title', ("one", "two words", "")),
    ('role', ("list", "presentation")),
)

# An operator with what it needs: the value is always drawn from the attributes
# above, so a selector either matches an element that exists or matches nothing,
# and "the engine found nothing" is never the answer to a typo.
# `{v}` is the value as the element carries it and `{V}` the same value turned
# upper case, so a selector asks for `lang=EN` where the tree says `lang="en"`.
# That distinction is not decoration: in an HTML document a legacy attribute's
# *value* is matched ASCII-case-insensitively, `lang` among them, and an engine
# that compares the raw strings differs from one that lower-cases both sides —
# while for `data-kind`, which is not a legacy attribute, both must be
# case-sensitive. Left to chance the pools above only line that up in a few per
# cent of cases, so the grammar asks on purpose.
ATTR_SELECTOR = ("[{k}]", "[{k}={v}]", "[{k}={V}]", "[{k}^={v}]", "[{k}$=one]",
                 "[{k}*={v}]", "[{k}~={v}]", "[{k}|=en]")

PSEUDO_SIMPLE = (":first-child", ":last-child", ":only-child", ":empty", ":root", ":first-of-type", ":last-of-type", ":nth-child(2)", ":nth-child(2n+1)",
                 ":nth-child(3n)", ":nth-of-type(2)", ":nth-last-child(2)",
                 ":not(.alpha)", ":is(.beta, .gamma)", ":where(span, em)",
                 ":has(> span)", ":has(.alpha)", ":lang(en)", "[data-kind]:not([title])",
                 ":nth-child(even)")

COMBINATORS = (" ", " > ", " + ", " ~ ")

# One property per selector, for the cascade question. These are the properties
# that read back exactly as written in all three implementations (`0px` where the
# `*` rule left them alone and `7px` where a rule set them), that are not
# inherited, and that the layout does not actualize into something else —
# `width` and `height` are out because jsdom answers them with the value layout
# would have used and, having no layout, says `auto`: an element Blink marks and
# jsdom does not is an instrument disagreement, not a selector finding. The
# three inherited members of the pool are safe for the same reason the rest are:
# the `*` rule gives every element its own declaration, so nothing inherits.
# `width` and `height` were kept only after that was measured, and
# `outline-width` and the four `border-*-width` were dropped because they read
# `0px` through a rule that set `7px`: a border width without a border style is
# no width at all, in this engine and in both references alike. `block-size` and
# `inline-size` were in and are out for the opposite reason — the two references
# did not read them the same way, Blink actualizing a logical size to the box it
# resolved to, which is one case where the *instrument* was the disagreement and
# no selector was in question at all. That was found by counting the answers the
# references would not agree on, so it is worth saying plainly: a property the
# three read differently is not a weaker test, it is a test of nothing, and the
# pool is what the corpus measured, not what looks inert.
MARKER_POOL = ("outline-offset", "padding-left", "padding-right", "padding-top",
               "padding-bottom", "margin-left", "margin-top", "min-width", "max-width",
               "tab-size", "column-gap", "letter-spacing", "word-spacing")
MARK = "7px"
CANARY_CLASS = "canary"
# The two rules that prove the instrument is reading: one the tree must satisfy,
# one it must not. They keep properties of their own so that a marker rule for a
# selector can never be what makes them pass, and they reach the element by class
# rather than by id, because an id is not unique once the parser has finished.
# And neither may be a property that can arrive from an ancestor: the positive
# canary has to be readable *because of its own rule*, which is why
# `text-underline-offset` is not used here even though it is the most convenient
# length in the sheet — finding 751 measured it marking elements its own selector
# never matched, in all three engines. `translate` is not inherited, is not
# actualized against layout, and is not in `MARKER_POOL`.
CANARY_ON = "translate"
CANARY_OFF = "row-gap"
CANARY_OK = "pos-ok,neg-ok"


def _element(rng: random.Random, depth: int, made: list[str], size: int) -> str:
    """One element and its subtree, written as it is read: opened, filled, closed."""
    tag = rng.choice(TAGS)
    made.append(f"e{len(made) + 1}")
    attrs = f' id="{made[-1]}"'
    if rng.random() < 0.62:
        attrs += ' class="' + " ".join(rng.sample(CLASSES, rng.randint(1, 2))) + '"'
    for key, values in ATTRS:
        if rng.random() < 0.28:
            attrs += f' {key}="{rng.choice(values)}"'
    if rng.random() < 0.10:
        attrs += " hidden"
    kids = ""
    if depth > 0 and rng.random() < 0.72:
        parts = []
        for _ in range(rng.randint(1, 3)):
            if len(made) >= size:
                break                            # the budget is the whole tree's
            parts.append(_element(rng, depth - 1, made, size))
        kids = "".join(parts)
    return f"<{tag}{attrs}>{kids}</{tag}>"


def _add_class_to_first_element(body: str, klass: str) -> str:
    """Put `klass` on the first element of a generated tree, as written.

    Written as surgery on the string rather than threaded through the tree
    builder, because the canary must not be a thing a selector can reach: the
    class is not in `CLASSES`, so no generated selector mentions it and no
    answer in the case changes because it is there.
    """
    end = body.index(">")                       # the first start tag's own `>`:
    # every attribute value this generator writes is quoted and holds no `>`.
    tag = body[:end + 1]
    if ' class="' in tag:
        tag = tag.replace(' class="', f' class="{klass} ', 1)
    else:
        tag = tag[:-1] + f' class="{klass}">'
    return tag + body[end + 1:]


def build_tree(rng: random.Random, size: int, index: int) -> tuple[str, list[str]]:
    """A canonical tree as HTML, and its element ids in document order.

    Every element gets an `id`, and the program prints ids rather than counts,
    so an answer names which elements were found and in what order: a selector
    that finds the right three in the wrong order is a bug, and a number would
    have hidden it.
    """
    made: list[str] = []
    parts = []
    while len(made) < size:
        parts.append(_element(rng, 2 + (index % 3), made, size))
    return "".join(parts), made


def _value(raw: str) -> str:
    """An attribute value, written the way a selector may hold it.

    A bare value in an attribute selector is an *identifier*, so it may not be
    empty and may not contain a space — `[title=two words]` and `[role=]` are
    not selectors at all, and every implementation says so. Those two shapes do
    occur in the pools above, because they are what real pages put in
    attributes, so the value is quoted whenever it is not an identifier. Left
    unquoted, the generated program asked three engines to parse something
    none of them accepts: not a difference, and the count of cases excluded "no
    implementation can parse it" is what made that visible.
    """
    ident = raw and raw[0].isalpha() or raw[0:1] == "-"
    for ch in raw:
        ident = ident and (ch.isalnum() and ch.isascii() or ch in "-_")
    return raw if ident else '"' + raw.replace('"', '\\"') + '"'


def _compound(rng: random.Random) -> str:
    """`div.alpha[data-kind=box]:not(.beta)` — one complex selector's parts."""
    one = ""
    if rng.random() < 0.55:
        one += rng.choice(TAGS)
    elif rng.random() < 0.25:
        one += "*"
    if rng.random() < 0.45:
        one += "#e" + str(rng.randint(1, 14))
    if rng.random() < 0.55:
        one += "." + rng.choice(CLASSES)
    if rng.random() < 0.30:
        template = rng.choice(ATTR_SELECTOR)
        key, values = rng.choice(ATTRS)
        value = rng.choice(values)
        one += template.format(k=key, v=_value(value), V=_value(value.upper()))
    if rng.random() < 0.45:
        one += rng.choice(PSEUDO_SIMPLE)
    return one or "." + rng.choice(CLASSES)


def selector(rng: random.Random) -> str:
    """One selector, from a grammar rather than a list of favourites.

    One to three compound selectors joined by a combinator, and sometimes two of
    those in a list. That is where the interesting behaviour of a selector engine
    lives — the rightmost simple selector is matched, the rest is walked — and a
    flat `.class` on its own teaches nothing that `tests/wpt` does not.
    """
    out = _compound(rng)
    for _ in range(rng.randint(0, 2)):
        out += rng.choice(COMBINATORS) + _compound(rng)
    if rng.random() < 0.18:
        out += ", " + selector(rng)
    return out


def make_case(seed: int, index: int, size: int = 0) -> dict:
    """One case: the page, the selectors drawn from the grammar, and one program
    that asks three questions of each.

    `size` 0 takes its size from the case number, so a run of four hundred asks
    about trees of four shapes rather than four hundred of one.
    """
    rng = random.Random(f"litebird-selectors:{seed}:{index}")
    if not size:
        size = 10 + (index % 4) * 6
    body, ids = build_tree(rng, size, index)
    # The canary rides on the first element, by class and not by id: `<a>` around
    # a block child is duplicated by the HTML parser's adoption agency, so an id
    # written once in the page can be carried by two elements in the document —
    # see the note on TAGS. `className` is not a selector, so the instrument does
    # not lean on the thing it is there to make trustworthy.
    body = _add_class_to_first_element(body, CANARY_CLASS)
    seen: list[str] = []
    while len(seen) < rng.randint(6, min(12, len(MARKER_POOL))):
        candidate = selector(rng)
        if candidate not in seen and len(candidate) < 90:
            seen.append(candidate)
    if len(seen) > len(MARKER_POOL):        # one property per selector, no reuse
        raise ValueError(f"{len(seen)} selectors, {len(MARKER_POOL)} marker properties")
    # Each selector gets one rule, each rule one property of the pool, and the
    # canaries two properties none of the rules uses — all of it in one `<style>`,
    # because a second one opened inside the first is text to a raw-text element,
    # and the rules it "swallowed" came back as content in the tree. Written one
    # rule to a line: `diff_selectors.py --mutation` rewrites a line to plant a
    # cascade-only difference, and a rule it cannot find by name is a control that
    # fails loud.
    rules = [f"{sel} {{ {MARKER_POOL[i]}: {MARK} }}" for i, sel in enumerate(seen)]
    base = "; ".join(f"{prop}: 0px" for prop in MARKER_POOL)
    base += f"; {CANARY_ON}: 0px; {CANARY_OFF}: 0px"
    sheet = ("<style>* { " + base + " }\n"
             + "\n".join(rules)
             + f"\n.{CANARY_CLASS} {{ {CANARY_ON}: {MARK} }}"
             + f"\n.{CANARY_CLASS}-missing {{ {CANARY_OFF}: {MARK} }}\n</style>")
    html = ("<!DOCTYPE html><html><head><title>selector case</title>" + sheet + "</head><body>"
            + body + "</body></html>")
    lines = [
        "const SELS = " + json.dumps(seen) + ";",
        # The tree, stated before any selector is asked: the same list of ids in
        # the same order in every engine, so a difference below is an answer
        # about a selector and not two engines holding two trees. Walked out of
        # the document rather than selected, because `*` is not the thing under
        # test and an ORDER line that disagrees belongs to the parser.
        "const every = Array.from(document.getElementsByTagName('*')).filter(e => e.id);",
        "OUT('ORDER=' + every.map(e => e.id).join(','));",
        # Each question stands on its own. Without the guard, one missing method
        # ends the program, and every selector after it reads as "no answer" —
        # a DOM gap would drown the selector column it happens to sit in. A
        # selector that throws is answered with the name of what threw, which is
        # comparable across engines where the message is not.
        "function ask(f) { try { return String(f()); } catch (e) {"
        " return 'THREW:' + (e && e.name ? e.name : typeof e); } }",
        # The instrument, before anything is measured with it: an element the case
        # marks must read marked, and nothing may read marked where the rule names
        # an id the tree does not have. A page whose cascade does not run at all —
        # an engine that never restyled after `<style>` was added, a stylesheet
        # this case's own text broke — would otherwise answer the fourth question
        # with `0px` for everything and read as an engine whose cascade matches
        # nothing. `diff_selectors.py` refuses a case on a failed canary.
        "const MARK = " + json.dumps(list(MARKER_POOL[:len(seen)])) + ";",
        "const has = (e, c) => (' ' + e.className + ' ').indexOf(' ' + c + ' ') >= 0;",
        "OUT('CANARY=' + ask(() => { const hit = every.find(e => has(e, " + json.dumps(CANARY_CLASS) + "));",
        "  if (!hit) return 'pos-missing-element';",
        "  const on = getComputedStyle(hit)[" + json.dumps(CANARY_ON) + "] === " + json.dumps(MARK) + ";",
        "  const leak = every.some(e => getComputedStyle(e)[" + json.dumps(CANARY_OFF)
        + "] === " + json.dumps(MARK) + ");",
        "  return (on ? 'pos-ok' : 'pos-miss') + ',' + (leak ? 'neg-leak' : 'neg-ok'); }));",
        "const STYLED = every.map(e => getComputedStyle(e));",
        "for (let i = 0; i < SELS.length; i++) {",
        "  const s = SELS[i];",
        "  const painted = ask(() => every.filter((e, j) => STYLED[j][MARK[i]] === "
        + json.dumps(MARK) + ").map(e => e.id).join(','));",
        "  const hits = ask(() => Array.from(document.querySelectorAll(s)).map(e => e.id).join(','));",
        "  const yes = ask(() => every.filter(e => e.matches(s)).map(e => e.id).join(','));",
        "  const near = ask(() => every.map(e => { const c = e.closest(s);"
        " return c ? c.id : '-'; }).join(','));",
        "  OUT(s + ' | hits=' + (hits || '-') + ' | matches=' + (yes || '-')"
        " + ' | closest=' + (near || '-') + ' | styled=' + (painted || '-'));",
        "}",
    ]
    # `OUT(s)` is the program's only way of saying anything, and each runner
    # supplies it: the engine and jsdom print what it is handed, and the
    # reference driver collects it instead, because a page evaluated over the
    # debugging protocol returns a value rather than a line of stdout. One
    # program, three ways of hearing it.
    code = "\n".join(["function OUT(s) { console.log(s); }"] + lines)
    return {"name": f"case-{index:04d}", "html": html, "selectors": seen,
            "ids": ids, "code": code}


def make_cases(count: int, seed: int, size: int = 0) -> list[dict]:
    return [make_case(seed, i, size) for i in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="generate the selector-differential cases")
    parser.add_argument("--count", type=int, default=400)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="elements per tree (0: from the case number)")
    parser.add_argument("--json", default="", help="write the cases as one JSON array")
    parser.add_argument("--case", type=int, default=0, help="print one case and stop")
    parser.add_argument("--grammar", action="store_true", help="print the grammar's shape")
    args = parser.parse_args(argv)

    if args.grammar:
        print(f"tags        {', '.join(TAGS)}")
        print(f"classes     {', '.join(CLASSES)}")
        print(f"attributes  {', '.join(k for k, _ in ATTRS)}")
        print(f"pseudo      {len(PSEUDO_SIMPLE)} of them, and the combinators "
              f"{', '.join(c.strip() or 'descendant' for c in COMBINATORS)}")
        return 0

    cases = make_cases(1 if args.case else args.count, args.seed, args.size)
    if args.case:
        case = make_case(args.seed or 1, args.case, args.size)
        print(f"--- {case['name']}: the page\n{case['html']}")
        print(f"--- the selectors\n" + "\n".join(case["selectors"]))
        print(f"--- the program\n{case['code']}")
        return 0
    if args.json:
        with open(args.json, "w", encoding="utf-8") as handle:
            json.dump(cases, handle)
    print(f"{len(cases)} cases, seed {args.seed}, "
          f"{sum(len(c['selectors']) for c in cases)} selectors, "
          f"{sum(len(c['ids']) for c in cases)} elements")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
