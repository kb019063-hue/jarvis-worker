# Finding 1244 — a media query list is not the text that was typed

`window.matchMedia(q).media` answered `q`, character for character, so
`matchMedia('SCREEN').media` was `SCREEN` where Chromium 158.0.8127.0 answers
`screen`; `matchMedia('screen or print').media` was a query where the browser
answers `not all`, because the grammar does not take `or` between media types;
and `matchMedia('all and (min-width: 1px)').media` kept the `all` the browser
leaves out when a condition follows it.

A `MediaList` serialised its alternatives (Phase 864) and dropped the empty
ones, so `screen,,print` read `screen, print` with a length of 2 where the
browser reads `screen, not all, print` with a length of 3; `,` read as the
empty list where the browser has two `not all`s; and a `@media` rule's
`cssText` wrote its prelude as it was typed.

The rule the browser follows is CSSOM §4.2's "serialize a media query list"
with Media Queries 4 §3.1's error handling: each alternative canonical, an
empty one and one that does not parse both `not all`, and the list that is
empty or all whitespace the empty string. The engine had the grammar already —
`evaluate_media_query` is Phase 949's, and it answers that a query which does
not parse is `not all` — but asked it only of matching.

Phase 1244 asks it of the text: one canonicaliser in `DomBindings.cpp`, beside
the evaluator, which `MediaList` (text, length, items, `appendMedium`,
`deleteMedium`), a `@media` rule's prelude and `matchMedia().media` all read
through. Matching still reads the text the page asked.

132 cases were asked of Chromium 158 and this engine through one script
(`build/reference/media.cjs` for the reference browser, `--run-script` here):
131 agree, and the 2 answers that do not are one case — an `@media` rule whose query
ends inside a group, which the browser's CSS parser refuses outright and this
engine keeps, with its list properly `not all`. That is the parser's row and
not the list's.

The same reading — what a group's own text is — found a second shape the text
hides: a group that holds something the browser cannot read as a feature is
`<general-enclosed>` and is written back **as typed**, while a feature is
rewritten (`(bogus)` stays `(bogus)`, `(min-width : 1px)` becomes
`(min-width: 1px)`); and `and(` with no space is a function token, so
`(min-width:1px)and(max-width:9px)` is no query at all — `not all`.
