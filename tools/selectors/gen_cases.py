#!/usr/bin/env python3
"""Cases for the selector differential: a tree, a grammar, and one program.

Nothing here is an expectation. Each case is an HTML tree, a list of selectors
drawn from the Selectors 4 grammar, and one program that asks four questions of
each selector — which elements `document.querySelectorAll` returns, which of the
elements answer true to `matches()`, what `closest()` finds from each, and which
elements the *cascade* marks with it — and one question per *pair*: of two rules
that both select an element, which one the browser honours. The fourth question
is asked because this engine has two selector implementations: `SelectorList::matches` for scripts and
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
# `width` and `height` were kept only after that was measured, and the four
# `border-*-width` were dropped because they read `0px` through a rule that set
# `7px`: a border width without a border style is no width at all, in this
# engine and in both references alike. `block-size` and `inline-size` were in
# and are out for the opposite reason — the two references did not read them the
# same way, Blink actualizing a logical size to the box it resolved to, which is
# one case where the *instrument* was the disagreement and no selector was in
# question at all. That was found by counting the answers the references would
# not agree on, so it is worth saying plainly: a property the three read
# differently is not a weaker test, it is a test of nothing, and the pool is
# what the corpus measured, not what looks inert.
#
# Three that were dropped for that reason came back in Phase 781, because the
# defect was the engine's and is fixed: `outline-width` (64 selectors),
# `scroll-margin-top` (40) and `inset-block-start` (22) read `0px`, `""` and
# `""` here where jsdom 31 and Chromium 158 both gave the declared value. They
# are the same kind of property as the rest — a `<length>` written `7px` and
# read `7px`, not inherited, not actualized by layout — and they were only ever
# out for the reason the pool exists to avoid. The four `border-*-width` stay
# out: there the engine agrees with both references, and `0px` is the right
# answer.
MARKER_POOL = ("outline-offset", "outline-width", "padding-left", "padding-right", "padding-top",
               "padding-bottom", "margin-left", "margin-top", "min-width", "max-width",
               "tab-size", "column-gap", "letter-spacing", "word-spacing",
               "scroll-margin-top", "inset-block-start")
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
# The canary that carries a *pair*: two rules on the same property and the same
# element, one at each mark. What it asserts is only that the element read one of
# the two — never which one. It proves the page's sheet was applied to a property
# two rules compete for, which is the mechanism the pair question needs; asserting
# the winner here would record an expectation, and a real specificity bug in this
# engine would then refuse the case instead of naming it as a disagreement.
CANARY_PAIR = "text-indent"
CANARY_OK = "pos-ok,neg-ok,pair-ok"

# The mark a pair's two rules set, and the base the `*` rule leaves on every
# element. The second mark is a value of its own and not the base value, and that
# is a correction to the shape this task was opened with ("a winner at 7px, a
# loser at 0px"): with the loser at the base, "the rule that lost was applied
# here" and "no rule was applied here" are the same reading, and the report is
# asked to tell a *did it apply* difference from a *which rule won* difference.
# Two marks make both visible, and both were measured reading back as written.
MARK_OTHER = "3px"
# One property per pair, kept out of MARKER_POOL so that a pair rule and a solo
# rule can never touch one property. Measured the way MARKER_POOL was: run as a
# pair over 400 cases, and the three implementations read both marks back on
# every element of every case, with nothing left at the base value and nothing
# that read as anything else.
PAIR_POOL = ("margin-right", "margin-bottom", "min-height", "max-height")


def _element(rng: random.Random, depth: int, made: list[str], size: int,
             facts: list[dict], ancestors: tuple[str, ...] = ()) -> str:
    """One element and its subtree, written as it is read: opened, filled, closed.

    `facts` records, for every element, exactly what a selector may be built out
    of — tag, classes, attribute values, and the ids of its ancestors — so that a
    *pair* of selectors can be written that is certain to select one element
    without a browser being asked first. Nothing here draws from `rng` that did
    not draw before this existed: the tree, and the selector list drawn from it,
    are the ones this corpus had.
    """
    tag = rng.choice(TAGS)
    made.append(f"e{len(made) + 1}")
    attrs = f' id="{made[-1]}"'
    classes: list[str] = []
    values: dict[str, str] = {}
    if rng.random() < 0.62:
        classes = rng.sample(CLASSES, rng.randint(1, 2))
        attrs += ' class="' + " ".join(classes) + '"'
    for key, values_of in ATTRS:
        if rng.random() < 0.28:
            values[key] = rng.choice(values_of)
            attrs += f' {key}="{values[key]}"'
    if rng.random() < 0.10:
        attrs += " hidden"
    facts.append({"id": made[-1], "tag": tag, "classes": list(classes),
                  "attrs": values, "ancestors": ancestors})
    kids = ""
    if depth > 0 and rng.random() < 0.72:
        parts = []
        for _ in range(rng.randint(1, 3)):
            if len(made) >= size:
                break                            # the budget is the whole tree's
            parts.append(_element(rng, depth - 1, made, size, facts,
                                  ancestors + (made[-1],)))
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


def build_tree(rng: random.Random, size: int, index: int) -> tuple[str, list[str], list[dict]]:
    """A canonical tree as HTML, and its element ids in document order.

    Every element gets an `id`, and the program prints ids rather than counts,
    so an answer names which elements were found and in what order: a selector
    that finds the right three in the wrong order is a bug, and a number would
    have hidden it.
    """
    made: list[str] = []
    facts: list[dict] = []
    parts = []
    while len(made) < size:
        parts.append(_element(rng, 2 + (index % 3), made, size, facts))
    return "".join(parts), made, facts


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


def _pair_for(rng: random.Random, facts: list[dict]) -> tuple[str, str, str, bool] | None:
    """`(shape, first, second, tie)` for two selectors that both pick out one element.

    The element is chosen from the tree and both selectors are built from what it
    actually carries — its tag, its classes, one of its attribute values, an
    ancestor's class — so the two rules are certain to reach the same element, and
    whether they are *contested* there is a fact of the case and not a hope. Where
    they also reach other elements the answer is a set, which is the interesting
    part: the question is not "does a rule apply" but "which rule a browser honours
    on the elements it applies to twice".

    `tie` says the two selectors carry the same specificity, which is the case
    where the *order* of the two rules alone decides — `--mutation` needs one of
    those to swap, because swapping it changes the winner and nothing else in the
    page.

    No expectation is recorded here. Which of the two wins is whatever the three
    implementations say; the generator only decides who is in the contest.
    """
    for _ in range(8):
        e = rng.choice(facts)
        classes = e["classes"]
        options: list[tuple[str, str, str, bool]] = []
        if len(classes) >= 2:
            options.append(("two-classes", f".{classes[0]}", f".{classes[1]}", True))
        if classes:
            options.append(("id-then-class", f"#{e['id']}", f".{classes[0]}", False))
            options.append(("class-then-id", f".{classes[0]}", f"#{e['id']}", False))
            options.append(("tag-then-class", f"{e['tag']}.{classes[0]}", f".{classes[0]}", False))
        if classes and e["attrs"]:
            key, value = rng.choice(sorted(e["attrs"].items()))
            options.append(("attribute-then-class", f"[{key}={_value(value)}]",
                            f".{classes[0]}", True))
            options.append(("class-then-attribute", f".{classes[0]}",
                            f"[{key}={_value(value)}]", True))
            spare = [name for name in CLASSES if name not in classes]
            if spare:
                options.append(("not-class", f".{classes[0]}:not(.{rng.choice(spare)})",
                                f".{classes[0]}", False))
        up = [name for fact in facts if fact["id"] in e["ancestors"] for name in fact["classes"]]
        if classes and up:
            options.append(("descendant", f".{rng.choice(up)} .{classes[0]}",
                            f".{classes[0]}", False))
            options.append(("child", f".{rng.choice(up)} > .{classes[0]}",
                            f".{classes[0]}", False))
        apart = [name for name in sorted({c for fact in facts for c in fact["classes"]})
                 if name not in classes]
        if apart:
            # A pair that must not overlap at all: the id selects this element, the
            # class another one. A harness that assumed a contest would still pass
            # this, and that is what it is here to stop.
            options.append(("apart", f"#{e['id']}", f".{rng.choice(apart)}", False))
        if not options:
            continue
        ties = [option for option in options if option[3]]
        loose = [option for option in options if not option[3] and option[0] != "apart"]
        alone = [option for option in options if option[0] == "apart"]
        roll = rng.random()
        bucket = ties if roll < 0.5 else (loose if roll < 0.94 else alone)
        if not bucket:
            continue                 # this element cannot carry the shape asked for
        return rng.choice(bucket)
    return None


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
    """One case: the page, the selectors drawn from the grammar, the pairs, and
    one program that asks every question of each.

    `size` 0 takes its size from the case number, so a run of four hundred asks
    about trees of four shapes rather than four hundred of one.
    """
    rng = random.Random(f"litebird-selectors:{seed}:{index}")
    if not size:
        size = 10 + (index % 4) * 6
    body, ids, facts = build_tree(rng, size, index)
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
    # canaries properties none of the solo rules uses — all of it in one `<style>`,
    # because a second one opened inside the first is text to a raw-text element,
    # and the rules it "swallowed" came back as content in the tree. Written one
    # rule to a line: `diff_selectors.py --mutation` exchanges two lines to plant a
    # difference only the pair column can see, and a rule it cannot find by name is
    # a control that fails loud.
    #
    # The pairs, and which rule of each is written first. One property per pair,
    # the first rule at `MARK` and the second at `MARK_OTHER`: an element both
    # selectors pick out reads whichever rule the browser honours there, and that
    # reading is the answer. Drawn *after* the solo selectors, from `facts` and not
    # from the generator's stream, so the list the DOM columns ask about is the one
    # this corpus has always asked about.
    pairs: list[dict] = []
    used = set(seen)
    wanted = rng.randint(1, min(3, len(PAIR_POOL)))
    tries = 0
    while len(pairs) < wanted and tries < 40:
        tries += 1
        built = _pair_for(rng, facts)
        if built is None:
            continue
        shape, first, second, tie = built
        if first in used or second in used or first == second:
            continue
        pairs.append({"a": first, "b": second, "prop": PAIR_POOL[len(pairs)],
                      "shape": shape, "tie": tie})
        used.update((first, second))
    # Which property marks which selector. Rotated by the case number rather
    # than taken in the pool's order: a case has at most twelve selectors and
    # the pool is longer than that, so `MARKER_POOL[i]` made every property past
    # the twelfth unreachable -- `word-spacing` was never drawn in 400 cases, and
    # a property that is in a pool nobody draws from is a decoration. Rotating
    # draws no number from `rng`, so the trees, the selector list and the pairs
    # are the ones the seed has always made; only which rule carries which mark
    # moves. Every pooled property is then drawn hundreds of times over a run,
    # and `diff_selectors.py` counts them and fails if one is left out.
    marks = [MARKER_POOL[(index + i) % len(MARKER_POOL)] for i in range(len(seen))]
    rules = [f"{sel} {{ {marks[i]}: {MARK} }}" for i, sel in enumerate(seen)]
    rules += [f"{pair['a']} {{ {pair['prop']}: {MARK} }}" for pair in pairs]
    rules += [f"{pair['b']} {{ {pair['prop']}: {MARK_OTHER} }}" for pair in pairs]
    base = "; ".join(f"{prop}: 0px" for prop in
                     list(MARKER_POOL) + [pair["prop"] for pair in pairs]
                     + [CANARY_ON, CANARY_OFF, CANARY_PAIR])
    sheet = ("<style>* { " + base + " }\n"
             + "\n".join(rules)
             + f"\n.{CANARY_CLASS} {{ {CANARY_ON}: {MARK} }}"
             + f"\n.{CANARY_CLASS}-missing {{ {CANARY_OFF}: {MARK} }}"
             + f"\n.{CANARY_CLASS} {{ {CANARY_PAIR}: {MARK_OTHER} }}"
             + f"\n.{CANARY_CLASS}.{CANARY_CLASS} {{ {CANARY_PAIR}: {MARK} }}\n</style>")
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
        "const MARK = " + json.dumps(marks) + ";",
        # What a pair's two rules set, in the order the sheet writes them. The
        # program reads both marks back and names which elements carry each, so
        # "the second rule won here" and "the first rule won here" are two
        # answers, and neither of them is a guess made by the harness.
        "const PAIRS = " + json.dumps([[pair["a"], pair["b"], pair["prop"]]
                                       for pair in pairs]) + ";",
        "const PAIR_MARK = " + json.dumps([MARK, MARK_OTHER]) + ";",
        "const has = (e, c) => (' ' + e.className + ' ').indexOf(' ' + c + ' ') >= 0;",
        "OUT('CANARY=' + ask(() => { const hit = every.find(e => has(e, " + json.dumps(CANARY_CLASS) + "));",
        "  if (!hit) return 'pos-missing-element';",
        "  const on = getComputedStyle(hit)[" + json.dumps(CANARY_ON) + "] === " + json.dumps(MARK) + ";",
        "  const leak = every.some(e => getComputedStyle(e)[" + json.dumps(CANARY_OFF)
        + "] === " + json.dumps(MARK) + ");",
        # The pair's own half: a property two rules compete for must read as one
        # of them here. It does not say which, and must not — a case where this
        # engine picks the wrong winner has to be graded and named, not refused.
        "  const pair = getComputedStyle(hit)[\"" + CANARY_PAIR + "\"];",
        "  const pairRead = pair === " + json.dumps(MARK) + " || pair === " + json.dumps(MARK_OTHER) + ";",
        "  return (on ? 'pos-ok' : 'pos-miss') + ',' + (leak ? 'neg-leak' : 'neg-ok')"
        " + ',' + (pairRead ? 'pair-ok' : 'pair-miss'); }));",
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
        # The pair's members are asked the three DOM questions and not `styled`:
        # what the cascade did with them is the pair line below, which says which
        # of the two rules won where rather than only whether one applied. The
        # three are still asked because the report classifies a pair difference by
        # comparing what the cascade did with what *this engine's own* matcher
        # says it should have done, and that comparison needs them.
        "for (const pair of PAIRS) {",
        "  for (const m of [pair[0], pair[1]]) {",
        "    const hits = ask(() => Array.from(document.querySelectorAll(m)).map(e => e.id).join(','));",
        "    const yes = ask(() => every.filter(e => e.matches(m)).map(e => e.id).join(','));",
        "    const near = ask(() => every.map(e => { const c = e.closest(m);"
        " return c ? c.id : '-'; }).join(','));",
        "    OUT(m + ' | hits=' + (hits || '-') + ' | matches=' + (yes || '-')"
        " + ' | closest=' + (near || '-'));",
        "  }",
        "}",
        "for (let p = 0; p < PAIRS.length; p++) {",
        "  const prop = PAIRS[p][2];",
        "  const first = every.filter((e, j) => STYLED[j][prop] === PAIR_MARK[0]).map(e => e.id).join(',');",
        "  const second = every.filter((e, j) => STYLED[j][prop] === PAIR_MARK[1]).map(e => e.id).join(',');",
        "  OUT('PAIR:' + p + ' | a=' + (first || '-') + ' | b=' + (second || '-'));",
        "}",
    ]
    # `OUT(s)` is the program's only way of saying anything, and each runner
    # supplies it: the engine and jsdom print what it is handed, and the
    # reference driver collects it instead, because a page evaluated over the
    # debugging protocol returns a value rather than a line of stdout. One
    # program, three ways of hearing it.
    code = "\n".join(["function OUT(s) { console.log(s); }"] + lines)
    return {"name": f"case-{index:04d}", "html": html, "selectors": seen,
            "pairs": pairs, "ids": ids, "code": code, "marks": marks}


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
        for pair in case["pairs"]:
            print(f"--- the pair ({pair['shape']}, tie={pair['tie']}, {pair['prop']}): "
                  f"{pair['a']}  vs  {pair['b']}")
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
