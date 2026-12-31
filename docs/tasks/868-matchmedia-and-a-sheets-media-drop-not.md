# `matchMedia` and a sheet's `media` attribute drop `not`, and an unknown media type or feature matches

**Still open.** One evaluator answers `window.matchMedia()` and, since Phase
857, whether a `<style media="…">` sheet applies for `getComputedStyle`. It
reads `not` as nothing, and takes a media type or a feature it does not
know as matching. The parser's `@media` rules and what is painted are right.
Measured on 6 December 2026 by the landing session on `main` at `e145cf2`
(the same with #864), against jsdom 31.0.0, a screen 800 px wide:

**Phase 949** ([phase](../phases/949-matchmedia-honours-not-only-and-refuses-the-unknown.md),
[finding](../findings/949-not-was-read-as-nothing-and-everything-unknown-matched.md)) mends the evaluator:
Media Queries 4 §3 in `evaluate_media_query` — the comma list any-of, `only` a modifier, `not` negating the
whole of a type query and the first group of a condition query, `and` before `or`, a query that does not parse
`not all` even under `not` (`not not screen` false, `screen screen` false, `screen or print` false), an unknown
media type valid and matching nothing (`not bogus` true), an unknown feature or a value that does not fit its
grammar the third answer that cannot match, and the feature table a browser answers — resolution and the
`-webkit` pixel-ratio family, ratios, the device width, the boolean `(width)`, the usual-value features
(`display-mode`, `scripting`, `update`, `overflow-block`, `color-gamut`, `dynamic-range`, `forced-colors`,
`prefers-contrast`, `grid`, `monochrome`, `min-color`, `pointer: none`), the level-4 `or`, nesting, range and
`calc()` forms — with the landing session's table of the trues kept true, which the reverted Phase 870 had
answered false. The rule-list differential asks `not` and an unknown type among the sheet `media` attributes
too. The landing watch sent the phase back twice and both matrices are mended: a query whose text ends
inside a parenthesis is closed where the text ends (`screen and (min-width: 100px`, `((color)`), and the
second matrix's 22 — an exact width or height and a range (`(width: 800px)`, `(100px < width < 900px)`), a
`vw` length, `=` in the range form, `not` before the false `(monochrome)` in its six shapes (`screen and not
(monochrome)` among them), an unclosed `not (…` or `calc(`, and a CSS comment anywhere whitespace stands —
which also moved the window the evaluator asks: it is the page's own viewport now, the start-up screen only
where there is no realm, so `matchMedia`, a sheet's `media` and the parser's `@media` ask the same window.
`tests/suites/949-matchmedia-honours-not-only-and-refuses-the-unknown.cpp` holds both tables, the malformed
queries, the keep-true list, the sheets read through the cascade, and the 22 on a page 800 by 600.

**Done in Phase 1244** ([phase](../phases/1244-a-media-query-list-reads-back-as-cssom-serialises-it.md),
[finding](../findings/1244-a-media-query-list-is-not-the-text-that-was-typed.md)):
the canonical `MediaList` serialisation and the empty-alternative reads are the
one item Phase 949 left open here. `matchMedia(q).media`, a sheet's
`mediaText`/`length`/`item(i)`, a `@media` rule's list and its `cssText`
prelude, and `appendMedium`/`deleteMedium` all read through one canonicaliser
that asks the evaluator's own grammar: an empty alternative and one that does
not parse are `not all` and still count (`screen,,print` is
`screen, not all, print`, length 3; `,` is two `not all`s), a CSS comment
is whitespace wherever it stands, a group left open is closed where the text
ends (`((width)` is `((width))`), `all` before a condition is not written, and
the list that is all whitespace is empty with a length of 0. A group's own
content is read the same way (`((min-width:100px) and (max-width:900px))` is
`((min-width: 100px) and (max-width: 900px))`), a group Chromium cannot read is
`<general-enclosed>` and reads back as typed, and `and(` with no space is a
function token, so `(min-width:1px)and(max-width:9px)` is `not all`. 131 of 132
cases agree with Chromium 158.

**Done in Phase 1307** ([phase](../phases/1307-media-preludes-consume-component-values.md),
[finding](../findings/1307-the-media-prelude-stopped-inside-a-group.md)):
the CSSOM reader consumes groups in a media prelude before looking for its
block. An open group can consume the apparent block and subsequent rules to
EOF, leaving no rule; a group that closes can be followed by a real block or
statement.

**Done in Phase 1517**
([phase](../phases/1517-media-prelude-insert-rule-recovery.md),
[finding](../findings/1517-media-prelude-insert-rule-recovery.md)): the outer
`insertRule` scanner now consumes balanced component values, mending the six
balanced nested-block cases with 12 readings mended and none lost.

**Still open:** the independent paint parser's broader bracket, escape and
nested-block recovery, and the three media-prelude serialization differences
recorded in Phase 1307 (calculated-value folding, a quoted `(` and comment
preservation). Those are separate from the completed `insertRule` slice.

What was open before, as measured:

| the query | `matchMedia(q).matches` here | by the standard |
| :--- | :--- | :--- |
| `not all` | `true` | `false` |
| `not screen` | `true` | `false` |
| `not print` | `false` | `true` |
| `bogus` | `true` | `false` |
| `screen and (bogus-feature)` | `true` | `false` |
| `only screen`, `all and (max-width: 10px)` | `true`, `false` | the same |
| `not all and (max-width: 10px)` | `false` | `true` |

And a sheet under each as its `media` attribute, one rule that colours a
`div`:

| `<style media="…">` | `getComputedStyle` here | painted here | jsdom |
| :--- | :--- | :--- | :--- |
| `not all`, `not screen`, `bogus` | applied | not applied | not applied |
| `not print`, `not all and (max-width: 10px)` | not applied | applied | applied |
| `screen and (bogus-feature)` | applied | applied | not applied |
| `only screen` | applied | applied | applied |
| `all and (max-width: 10px)` | not applied | not applied | not applied |

`@media not all`, `@media not screen`, `@media not print` and `@media bogus`
inside a sheet are right in both. Before Phase 857 a sheet applied unless its
attribute had the letters `print` in it, so six of these eight were wrong
then too (`all and (max-width: 10px)` among them, which Phase 857 mended);
`not all and (max-width: 10px)` was right by accident and is wrong since.

How it was seen:

```
build/litebird --run-js 'console.log(matchMedia("not all").matches, matchMedia("not print").matches, matchMedia("bogus").matches)'    # true false true; the standard: false true false
```

## Tried in Phase 870, and reverted

#870 (Bittern) mended this row by handing the query to the parser: `not`
negates, a list is any-of, an unknown type does not match, and an unknown
feature makes its query false. It was carried on 7 December 2026 (#915) and
reverted on 8 December (#923), both on the person's word. Held against
Chromium 158 in the sandbox (`tools/watch/try.sh`), each query through
`matchMedia(q).matches`:

| the queries | wrong before | wrong with Phase 870 | mended | lost |
| :--- | ---: | ---: | ---: | ---: |
| 86 about `not`, `only`, lists, types, widths and malformed ones | 40 | 25 | 26 | 11 |
| 96 of the kind a page writes | 34 | 35 | 27 | 28 |
| 22 `<style media>` sheets, as `getComputedStyle` reads them | 11 | 6 | 7 | 2 |

What it lost is the other side of "an unknown feature is false": this engine
knows few features, and what a browser answers `true` to and this engine
does not read matched before, by accident. **Whoever takes this row keeps
these `true`**, each of which Chromium answers `true` and Phase 870 answered
`false`:

| the kind | queries |
| :--- | :--- |
| resolution | `(resolution: 1dppx)`, `(resolution: 96dpi)`, `(min-resolution: 1dppx)`, `(max-resolution: 1dppx)`, `(-webkit-min-device-pixel-ratio: 1)` |
| a ratio | `(aspect-ratio: 4/3)`, `(min-aspect-ratio: 1/1)`, `(min-device-aspect-ratio: 1/1)` |
| the device | `(device-width)`, `(max-device-width: 5000px)` |
| a feature in a boolean context | `(width)`, `(height)` |
| a feature with its usual value | `(display-mode: browser)`, `(scripting: enabled)`, `(update: fast)`, `(overflow-block: scroll)`, `(color-gamut: srgb)`, `(dynamic-range: standard)`, `(forced-colors: none)`, `(prefers-contrast: no-preference)`, `(grid: 0)`, `(monochrome: 0)`, `(min-color: 8)`, `(pointer: none)` (the last is the headless browser's own) |
| the grammar of level 4 | `(min-width: 100px) or (min-width: 5000px)`, `((min-width: 100px))`, `(min-width: 100px) and (not (min-width: 5000px))`, `not (not (min-width: 100px))`, `(400px <= width <= 800px)`, `(min-width: 100px) or (unknown-feature: 1)` |
| `calc()` in a value | `screen and (min-width: calc(50px + 50px))` |

So the mend is the one #870 made and a table of the features with it: a
feature is false when a browser does not know it either, and is answered
when it does. The code is at `eb30d9e` (`refs/pull/870/head`) with its
suite; its phase and its finding are in that commit and not on `main`. The
window it asked was 1024 by 768 where the page is 800 by 600, which has a
row of its own (`docs/tasks/915-matchmedia-asks-a-window-1024-wide-where-the-page-is-800.md`).

## Files

`src/js/DomBindings.cpp` (`evaluate_media_query`: `not`, `only`, an unknown
type, an unknown or malformed feature, each as Media Queries 4 §3 has it; the
parser's own evaluation of `@media` is right and could be the one), a suite
of its own, `tools/computed/rules.py` (a `not` and an unknown type among the
attributes it asks).

## Described in

Media Queries 4 §2.1 (`not`, `only`), §3 (an unknown type or feature makes
the query false); CSSOM View (`matchMedia`); Phase 857.
