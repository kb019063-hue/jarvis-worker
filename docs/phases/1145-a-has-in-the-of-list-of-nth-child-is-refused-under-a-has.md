# Phase 1145: a `:has()` in the `of` list of `:nth-child` is refused under a `:has()`

Another piece of task
[1116](../tasks/1116-is-and-where-do-not-forgive.md) — the piece the
forgiving list is not (that one is at work in #1144): the last place a nested
`:has()` still slipped through, which
[Phase 1133](1133-host-context-and-host-has-follow-the-browser.md) left open
when it threaded the refusal through the argument's `:is()`/`:where()`/`:not()`.

## What was wrong

Chromium 158 refuses a `:has()` anywhere inside the argument of a `:has()` —
Selectors 4: a `:has()` never stands inside a `:has()`. #1133 put the refusal
where the inner `:has()` stands: the parser threads an `in_has` flag from the
argument of a `:has()` into its compounds and into the lists of the
`:is()`/`:where()`/`:not()` inside it. One list of the argument was missed:
the `of` list of `:nth-child`, whose `parse_list` call stands in the
`nth-child` branch of `parse_pseudo`, not in the `not`/`is`/`where`/`has`
branch the flag was threaded through, and took no flag at all. On `main`
(and on #1133's head alike):

- `div:has(p:nth-child(2 of :has(span)))` — the selector parses, the sheet
  keeps a rule of it, `querySelector` answers and `matches` matches, where
  the browser throws `SyntaxError` at every script door and keeps no rule of
  the selector: 6 lines of the page `hh` (309), wrong since #1133 (33 lines
  of it before that phase, all the rest of them mended by it).

A `:has()` in the `of` list **at the top level** is no nesting and was never
in question: `:nth-child(1 of :has(span))`, `div:nth-child(1 of :has(span))`
and `p:nth-child(1 of :has(span))` are selectors the browser keeps (probe of
16 December 2026: `querySelector` answers, the rule keeps its
`selectorText`, the width applies), and this phase changes none of them.

## What changed

`src/dom/Selector.cpp`, one line and its note: the `of` list of
`:nth-child`/`:nth-last-child` is parsed with the `in_has` flag that came in —
a `:has()` met there fails at its own pseudo, so the selector is refused
exactly where every other nested `:has()` under a `:has()` argument is
refused, and the sheet drops the rule of it.

## Held against the browser

- the page `hh` (its generator, comment 7690425774, carries 44 selectors ×
  seven readings), `tools/watch/chrome.sh --files` against Chromium 158,
  `--run-script` on `main` (`e259f78`) and on this head:
  **309 lines; main differs on 74, this head on 68 — mended 6, LOST 0**; the
  six are the six readings of `div:has(:nth-child(1 of :has(span)))`
  (`querySelector`, `matches`, `closest`, the rule count, the
  `selectorText`, the width), the 68 that stay are the standing leftovers —
  `CSS.supports('selector(…)')` false for every selector (#922's piece) and
  the forgiving-`:is()` rows (#1144's piece, task 1116's own);
- a probe page of four `of`-list selectors against the same browser: the
  three top-level ones byte-agree on `main` and on this head (kept, matched,
  width applied), the nested one is refused on this head as the browser
  refuses it;
- the engine suite: **1032 suites pass**, among them this phase's own
  (`tests/suites/1145-a-has-in-the-of-list-of-nth-child-is-refused-under-a-has.cpp`):
  the refusal at every script door for `:nth-child` and `:nth-last-child`,
  the sheet keeping no rule, the top-level `of`-`:has()` selectors still kept
  and matched with their `selectorText`, the plain `of` list under a `:has()`
  still a selector, and #1133's refusal through `:not()`/`:is()`/`:where()`
  and the bare nesting unchanged.

## What is still open

Task 1116's own piece: the forgiving list of `:is()` and `:where()` (the 23
lines of `hhd` and 12 of `hh` this probe page still loses), at work in #1144;
`CSS.supports('selector(…)')` is false for every selector and is #922's task.
Nothing of this phase's own stays open.
