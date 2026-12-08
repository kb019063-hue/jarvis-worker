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
The landing watch's first matrix (8 December 2026, 226 queries six ways
against Chromium 158 and `main`) caught one loss and sent the phase back:
a query whose text ends inside a parenthesis — `screen and (min-width:
100px`, `((color)` — was called malformed, where Chromium and `main` close
what is open where the text ends and match it; the mend closes the group at
the text's end, in `matchMedia` and in a sheet's `media` attribute alike.
The evaluator's window stays 1024x768 — row
[`915-matchmedia-asks-a-window-1024-wide-where-the-page-is-800`](../tasks/915-matchmedia-asks-a-window-1024-wide-where-the-page-is-800.md)
owns that gap, and the one keep-true line whose answer turns on it
(`(400px <= width <= 800px)`, true at Chromium's 800-wide watch window,
false at 1024) is pinned with the pointer in the suite.

**What this does not fix:**

- The window the evaluator asks (row 915's own row).
- The canonical `MediaList` serialisation and the empty-alternative reads of
  the parsing row's task (`docs/tasks/915-a-malformed-media-query-matches.md`).
- No browser-equivalence claim is made beyond the specification's structure
  and the landing session's table.
