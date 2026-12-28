# A media feature a browser knows and this engine does not is false: `resolution`, `aspect-ratio`, `scripting`, a bare `(width)`, `or`, a nested condition

**No longer so: Phase 870 is reverted.** On 8 December 2026 the person had
#870 reverted (#923), and with it a media feature this engine does not know
matches again, as before 7 December. What this file measured is why: of 96
queries of the kind a page writes, Phase 870 mended 27 and lost the 28 in
the table below. The table is now in the file of the row it belongs to,
`docs/tasks/868-matchmedia-and-a-sheets-media-drop-not.md`, as what a mend
of that row must keep. What follows is the row as it was written.

Since Phase 870 a media feature the evaluator does not know makes the query
false, as Media Queries 4 says of an unknown feature; before it, anything
unknown matched. The rule is right, and the evaluator knows few features:
what a browser answers `true` to and this engine does not read is now
`false` in `window.matchMedia()` and in a sheet's `media` attribute, where
it was `true` by accident. Measured on 7 December 2026 by the landing
session: 96 queries of the kind a page writes, each run here and in
Chromium 158 (headless, 800 by 600, with thresholds that mean the same at
1024 by 768). `main` at `08cf868` differs from Chromium in 34 and Phase 870
in 35: 27 mended, each a query whose answer is `false`
(`(display-mode: standalone)`, `(min-resolution: 2dppx)`,
`(forced-colors: active)`, `(prefers-contrast: more)`, `not print`), and
these 28 lost, each `true` in Chromium:

| the kind | queries, each `false` here and `true` in Chromium |
| :--- | :--- |
| resolution | `(resolution: 1dppx)`, `(resolution: 96dpi)`, `(min-resolution: 1dppx)`, `(max-resolution: 1dppx)`, `(-webkit-min-device-pixel-ratio: 1)` |
| a ratio | `(aspect-ratio: 4/3)`, `(min-aspect-ratio: 1/1)`, `(min-device-aspect-ratio: 1/1)` |
| the device | `(device-width)`, `(max-device-width: 5000px)` |
| a feature in a boolean context | `(width)`, `(height)` |
| a feature with a value that is the usual one | `(display-mode: browser)`, `(scripting: enabled)`, `(update: fast)`, `(overflow-block: scroll)`, `(color-gamut: srgb)`, `(dynamic-range: standard)`, `(forced-colors: none)`, `(prefers-contrast: no-preference)`, `(grid: 0)`, `(monochrome: 0)`, `(min-color: 8)`, `(pointer: none)` (the last is the headless browser's own answer) |
| the grammar of level 4 | `(min-width: 100px) or (min-width: 5000px)`, `((min-width: 100px))`, `(min-width: 100px) and (not (min-width: 5000px))`, and `not (not (min-width: 100px))` on another page |
| `calc()` in a value | `screen and (min-width: calc(50px + 50px))` |

`true or unknown` is true in a media query (Media Queries 4 §3.2; a
container query is another matter since 2023): Chromium answers `true` to
`(min-width: 100px) or (unknown-feature: 1)`, and here it is `false`.
`getComputedStyle` reads an `@media` rule by a third reading, unchanged by
Phase 870: `@media (width >= 800px)` and
`@media (min-width: 100px) or (min-width: 5000px)` do not apply as it tells
it, and `@media not (unknown-feature: 1)` does, where Chromium has the
opposite of each; paint has the first right.

**Still open:** the table, feature by feature; `or` and a condition in
parentheses; `calc()`.

How it was seen:

```
printf '<!doctype html><body>x' > /tmp/mq.html
printf 'for (const q of ["(resolution: 1dppx)", "(aspect-ratio: 4/3)", "(width)", "(scripting: enabled)", "(min-width: 100px) or (min-width: 5000px)", "((min-width: 100px))"]) console.log(q, matchMedia(q).matches);' > /tmp/mq.js
build/litebird --run-script /tmp/mq.js /tmp/mq.html     # false, six times; a browser: true, six times
```

## Files

`src/css/CssParser.cpp` (`parse_single_media_query`, where each feature's
grammar is read and what is not one forces false),
`include/litebird/css/StyleSheet.hpp` (`MediaQuery`),
`src/js/DomStyleBindings.cpp` (how `getComputedStyle` reads an `@media`
rule), a suite of its own.

## Described in

Media Queries 4 §2.5 and §3.2 (the grammar and its three values), §4 to §7
(the features); Media Queries 5 (`scripting`, `display-mode`,
`dynamic-range`, the preferences); Phase 870; the trial of #870 in the
watch of 7 December (#915).
