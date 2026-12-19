# A media query that does not parse matches: `screen and`, `not not screen`, `screen screen`

A media query that is not one is `not all`: it does not match, and it is
serialised `not all`. Here some of them match, in `matchMedia`, in a
sheet's `media` attribute and in an `@media` rule alike. Measured on
7 December 2026 by the landing session against Chromium 158, and again on
8 December with Phase 870 reverted (#923), which is what the table has:

| the query | `matchMedia().matches` here | Chromium | `.media` here | Chromium |
| :--- | :--- | :--- | :--- | :--- |
| `screen and` | `true` | `false` | `screen and` | `not all` |
| `and` | `true` | `false` | `and` | `not all` |
| `not not screen` | `true` | `false` | `not not screen` | `not all` |
| `screen screen` | `true` | `false` | `screen screen` | `not all` |
| `screen or print`, for comparison | `false` | `false` | `screen or print` | `not all` |
| `(min-width: 100xx)` | `true` | `false` | as written | as written |
| `not`, `only` | `true` | `false` | as written | `not all` |
| `screen, , print` | `false` | `true` | `screen, , print` | `screen, not all, print` |

`<style media="screen and">` applies, as `getComputedStyle` reads it and as
painted, and so does `@media screen and { … }`; in Chromium neither does.
The serialisation of a query that does parse is not canonical either:
`SCREEN` reads back `SCREEN` where `screen`, `all and (min-width: 100px)`
as written where `(min-width: 100px)`, `(aspect-ratio: 4/3)` as written
where `(aspect-ratio: 4 / 3)`.

**Mended in Phase 1234** (`docs/phases/1234-a-media-query-that-does-not-parse-is-not-all.md`):
every line of the table but the one for comparison — the two sheets
(`media="screen and"` applies no longer, as `getComputedStyle` reads it and
as painted) and the serialisation (`SCREEN` reads `screen`,
`all and (min-width: 100px)` reads `(min-width: 100px)`, `(aspect-ratio: 4/3)`
reads `(aspect-ratio: 4 / 3)`, `not`, `only` and the other refusals read
`not all`, and `screen, , print` reads `screen, not all, print`). The one
evaluator the object model had moves beside the parser, and every reader asks
it; the probe `tools/computed/1234-media-query-grammar-probe.py` grades 545 of
548 answers against Chromium 158.

**Still open:** the `calc()` serialisation stays as written on purpose — the
browser re-serialises the calc's own operands (`calc(100px + 2em)` reads
`calc(2em + 100px)`), and that engine is not this one's to ask; the answers
are the same either way. And a `MediaList` reads its items through
`media_alternatives`, which drops an empty alternative — for
`screen, , print` the list's `mediaText` reads the row's law
(`screen, not all, print`) but `length` reads 2 and `item(1)` reads `print`;
whether Chromium counts the `not all` hole as an item was not measured.

How it was seen:

```
printf '<!doctype html><style media="screen and">#m{color:rgb(1,0,0)}</style><div id=m>m</div>' > /tmp/bad.html
printf 'for (const q of ["screen and", "not not screen", "screen screen", "screen or print"]) console.log(q, matchMedia(q).matches, matchMedia(q).media); console.log(getComputedStyle(document.getElementById("m")).color);' > /tmp/bad.js
build/litebird --run-script /tmp/bad.js /tmp/bad.html     # true three times and false once, each with the query as written, and rgb(1, 0, 0); a browser: false four times, "not all", and the body's colour
```

## Files

`src/css/CssParser.cpp` (`parse_single_media_query` and the list around
it: what is left over after a query is read, and a keyword where a type is
wanted), the serialiser of a `MediaList`, a suite of its own. Phase 1234
also moved the evaluator (`src/css/CssParser.cpp`,
`src/js/DomBindings.cpp`, `src/js/DomStyleBindings.cpp`,
`src/js/DomWindowBindings.cpp`, `include/litebird/css/StyleSheet.hpp`).

## Described in

Media Queries 4 §3.1 (error handling: a query that does not match the
grammar is `not all`); CSSOM §4.2 (serialising a media query);
the trial of #870 in the watch of 7 December (#915).
