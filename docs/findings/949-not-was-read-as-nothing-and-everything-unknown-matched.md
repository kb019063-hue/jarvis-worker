# Finding 949 — not was read as nothing, and everything unknown matched

**Severity:** the one evaluator behind `window.matchMedia()` and the
stylesheet's `media` list read `not` as nothing: `matchMedia("not all")`
answered `true`, a page asking the screen not to match was told it did. Any
media type or feature the evaluator did not know matched too —
`matchMedia("bogus")` was `true`, and a sheet under `media="bogus"` or
`media="screen and (bogus-feature)"` applied while its `@media` twin (the
parser's own evaluation) did not, so a script and the page it runs in
disagreed about which sheets were in the cascade. A page under
`media="not print"` lost its sheet; a page that meant to fence a sheet off
with `media="not all"` did not fence anything.

**Found by:** the task row itself, measured on 6 December 2026 by the
landing session against jsdom 31.0.0, and mended once before: Phase 870
handed the query to the parser and was reverted (#915/#923) because a parser
that knows fewer features than a browser answers `false` to what a browser
answers `true` — 28 of the 96 page-written queries of the watch lost. The
landing session left the row with the table of those trues and the
instruction to keep them; the first measure of this phase's evaluator
against that table is the suite.

**What changed:** Media Queries 4 §3 in the one evaluator — the grammar
(list any-of, `only`, `not` over the whole of a type query and the first
group of a condition query, `and` before `or`, malformed to `not all` under
`not` too), the unknown media type valid and matching nothing (`not bogus`
matches), the three-valued feature answer (unknown, not false — `or` with a
true is true, `not` leaves it unmatched), and the feature table: lengths
with `calc()`, ratios, resolutions and the `-webkit` pixel-ratio family,
orientation, the preference features, `color-gamut`, `color`, `monochrome`,
`grid`, `update`, `overflow-*`, `hover`, `pointer` (`none` — the headless
screen's answer), `scan`, `display-mode`, `scripting`, `forced-colors`,
each in the boolean context, and the level-4 range form in both directions.
The landing watch's matrices sent the phase back twice, each with a page of
its own. The first (8 December 2026, 226 queries six ways against Chromium
158 and `main`) caught a query whose text ends inside a parenthesis —
`screen and (min-width: 100px`, `((color)` — being called malformed, where
Chromium and `main` close what is open where the text ends and match it.
The second (1,150 answers over 230 queries) caught 22 more that `main` had
right and the first cut had wrong: an exact width or height and a range
(`(width: 800px)`, `(100px < width < 900px)`) — because the evaluator asked
a constant 1024x768 window where the page is 800 by 600, so the evaluator
now asks the realm's viewport, the start-up screen only where there is no
realm; a `vw` length; `=` in the range form; `not` before a feature that is
false (`(monochrome)` is the boolean context of a screen that is not
monochrome, and is false — `not (monochrome)` matches, before a type,
before a group, inside one, and over the whole of a type query, with
`screen and not (monochrome)` an operand's own `not`); an unclosed `not
(…` or `calc(`; and a CSS comment anywhere whitespace stands. The evaluator
asks the page's window now, so `matchMedia`, a sheet's `media` attribute
and the `@media` the parser already answered all ask the same one.

**What this does not fix:**

- The canonical `MediaList` serialisation and the empty-alternative reads of
  the parsing row's task (`docs/tasks/915-a-malformed-media-query-matches.md`),
  and the rest of that task's measured table and serialisation gaps.
- No browser-equivalence claim is made beyond the specification's structure
  and the landing session's tables.
