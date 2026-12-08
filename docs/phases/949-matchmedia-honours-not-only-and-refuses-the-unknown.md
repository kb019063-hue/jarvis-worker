# Phase 949 — matchMedia honours not and only, and the unknown is refused

**Finding:** [`docs/findings/949-not-was-read-as-nothing-and-everything-unknown-matched.md`](../findings/949-not-was-read-as-nothing-and-everything-unknown-matched.md)

Since Phase 857 one evaluator answers `window.matchMedia()` and the
stylesheet's `media` list the cascade asks — and it read `not` as nothing
and took any media type or feature it did not know as matching, so
`matchMedia("not all")` answered `true`, `matchMedia("bogus")` with it, and
a sheet under `media="not all"` applied while the same query inside an
`@media` rule (the parser's own evaluation) did not. This phase lands the
row: Media Queries 4 §3 in the one evaluator, with the landing session's
table of the queries a browser answers `true` kept true — the table the
reverted Phase 870 lost.

## What changed

- `evaluate_media_query` (src/js/DomBindings.cpp) is a Media Queries 4
  evaluator now, not string heuristics. The grammar of §3.1: a comma list is
  any-of; `only` is a modifier of a media type; `not` negates the whole of a
  type query and the first group of a condition query (`not (a) and (b)` is
  `(not a) and b`); `and` binds tighter than `or`, and an `and` after an
  `or` began does not parse; nothing but `and`/`or` may follow the first
  type or group, so `screen screen`, `screen (color)` and `screen or print`
  do not parse. A query that does not parse is `not all` — false whatever
  `not` stands before it (`not not screen` is false), which is the piece of
  the parsing row this evaluator keeps on the `matchMedia` side. Where the
  *text* of a query ends with a group still open, the group is closed where
  the text ends and the query is the one that results — a CSS token stream
  closes its constructs at the end of input — so `screen and (min-width:
  100px` and `((color)` match, in `matchMedia` and in a sheet's `media`
  attribute alike (the landing watch's matrix caught the first cut calling
  them malformed); anything but the text's end standing where the group
  ends is still a query that does not parse.
- An unknown media type is **valid** and matches nothing, so `bogus` is
  false and `not bogus` true; the known non-matching types (`print`,
  `speech`, the legacy names) answer the same way. A media condition gives
  the three answers §3.2 has: an unknown feature or a value that does not
  fit the feature's grammar is *unknown*, not false — `or` with a true
  answer is true (`(min-width: 100px) or (unknown-feature: 1)` matches, as
  Chromium answers), `and` with a false one is false, and a `not` leaves it
  unknown, so `not (bogus-feature)` still does not match.
- The feature table is the browser's, as far as the engine's window answers
  it: `width`/`height` and their device cousins with `min-`/`max-` (lengths,
  including a `calc()` of px terms), `aspect-ratio` and the device ratio,
  `resolution` with `dpi`/`dpcm`/`dppx`/`x` and the
  `-webkit-(min-|max-)?device-pixel-ratio` beside it, `orientation`,
  `prefers-color-scheme`, `prefers-reduced-motion`, `prefers-contrast`,
  `prefers-reduced-transparency`, `inverted-colors`, `forced-colors`,
  `dynamic-range` and the video one, `display-mode`, `scripting`,
  `color-gamut`, `color`, `color-index`, `monochrome`, `grid`, `update`,
  `overflow-block`/`overflow-inline`, `hover`/`any-hover`,
  `pointer`/`any-pointer`, `scan`, `environment-blending` — each in the
  boolean context too, and the level-4 range form (`(width >= 400px)`,
  `(400px <= width <= 800px)`, both directions, `<` and `>` strict). The
  window it asks is 1024x768, 1x, 4:3, with a mouse and no pointing device
  answer of `none` for `pointer` — the gap between that window and the page
  the engine lays out is row
  [`915-matchmedia-asks-a-window-1024-wide-where-the-page-is-800`](../tasks/915-matchmedia-asks-a-window-1024-wide-where-the-page-is-800.md)'s
  own row, not this one's: `(400px <= width <= 800px)` parses here and
  answers false at 1024 where Chromium's 800-wide watch window sat inside
  it, the one line of the keep-true table whose answer turns on that gap.
- The rule-list differential's corpus asks `not` and an unknown type among
  the sheet `media` attributes too (tools/computed/rules.py): three more
  `media-sheet` cases, whose answers both references agree on, so the
  ledger's debts do not move.

## The suite

`tests/suites/949-matchmedia-honours-not-only-and-refuses-the-unknown.cpp`
pins the row's first table (`not all` false, `not print` true, `bogus`
false, `screen and (bogus-feature)` false, `only screen` true,
`not all and (max-width: 10px)` true, `not bogus` true), the malformed
queries of the parsing row staying false under `not` (`screen and`,
`not not screen`, `screen screen`, `screen or print`, `not(min-width:
100px)`), the text ending inside a group closed where the text ends (the
watch's two, and the negation and the bad value inside them), the list
any-of and the empty query matching everything, the
landing session's keep-true table (resolution, a ratio, the device width,
`(width)` and `(height)`, the usual-value features, `or`, the nested group,
`not` over a group, `calc()` in a value), the false side of the same
families, the level-4 range form in both directions, and the second table
read through the cascade: a sheet under `not print` applies, one under
`not all`, `not screen`, `bogus` or `screen and (bogus-feature)` does not,
and a mediaText write re-evaluates the sheet (Phase 857's path) — with the
watch's two as sheet `media` attributes applying too.

## Checks

```
make test    901 suites (900 on main, this suite the new one), cross-origin 114/114
make conformance           1973/1973;  js 1154/1158;  dom 678/678;  url 1188/1188;  xml 1718/1718
make diff-trees SEED=20261110    1500/1500;  diff-xml exit 0
make diff-rules            200 cases, the ledger's debts exact, none new
make rules-selftest        green;  make diff-rules-mutation  nothing unreported
make render-conformance    Canvas toDataURL: 45016/45016 checks agree
make wpt                   9570/9824, the 254 recorded fails unchanged
```

## Still open

The window the evaluator asks (row 915's own row), the canonical
`MediaList` serialisation and the empty-alternative reads of the parsing
row's task, and the rest of that task's measured table. No
browser-equivalence claim is made beyond the specification's structure and
the landing session's table.
