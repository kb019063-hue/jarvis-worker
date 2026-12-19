# A media query that does not parse is `not all`, and the text reads canonically

**Phase 1234** closes row 137 (task 915): a media query that does not match
Media Queries 4 §3.1's grammar — a dangling `and`, a repeated modifier, an
extra media type, a misplaced `or`, a malformed range comparator — is
`not all`: it does not match, and it reads back `not all`, in `matchMedia`,
in a sheet's `media` attribute and in an `@media` rule alike. Before this
phase the readers answered as if the words they understood were the whole of
it: `matchMedia("screen and")` was true, a `media="screen and"` sheet applied
as `getComputedStyle` read it and as painted, and `@media screen and { … }`
applied, because `matchMedia`'s evaluator knew the grammar and every other
reader read the same text through a parser that knew less.

The one evaluator the object model had (`matchMedia`'s, Phase 949) moves into
the CSS layer beside the parser as `media_query_text_matches`
(`src/css/CssParser.cpp`), and every reader asks it: `matchMedia`
(`evaluate_media_query` in `src/js/DomBindings.cpp` becomes a thin realm
wrapper that supplies the page's own viewport, exactly as it did), a sheet's
`media` list and an `@media` rule in the cascade that paints
(`media_query_matches` in `src/js/DomStyleBindings.cpp` delegates), the one
behind `getComputedStyle`, and the canonical text. A rule the object model
reads cannot hold where the cascade that paints refuses it, nor the reverse.
`CssParser::parse_single_media_query` and the layout sheet's
`MediaQuery::matches` (`include/litebird/css/StyleSheet.hpp`) answer through
the same function, and the function is not rewritten: it moved, and the
window it asks about is the page's own realm viewport exactly as before —
the frame-size losses of #924's send-back stay main's answer (row 146's
fault, #1197's task).

The canonical text (`canonical_media_text`, same file) is what a `MediaList`
reads back and what `matchMedia(q).media` shows: a query that does not parse
reads `not all` where it stood (`screen, , print` reads
`screen, not all, print`), a type lowercases (`SCREEN` reads `screen`),
`all` drops where features follow it (`all and (min-width: 100px)` reads
`(min-width: 100px)`), a modified `all` keeps its type (`only all and
(color)` reads as written), a known feature re-serialises its name and its
value (`(COLOR: 8)` reads `(color: 8)`, `(WIDTH >= 768PX)` reads
`(width >= 768px)`, `(width>=768px)` reads `(width >= 768px)`,
`(aspect-ratio: 4/3)` reads `(aspect-ratio: 4 / 3)`), and a feature the
parser does not know is kept as written, capitals and inner spacing and all
(`(BOGUS-FEATURE: 3px)`, `( MIN-WIDTH : 100xx )`, `(width: 800 px)`,
`(grid: 2)`, `(100px <= width <= 200px)`, `(width == 800px)`), the way
Chromium keeps it. A condition's `not` is the whole condition — nothing may
follow it (`not (color) or (color)` is `not all`) — no operand of a condition
chain carries its own `not` (`(color) and not (monochrome)` is `not all`,
where `screen and not (monochrome)` is the type form's own shape), and the
`and` and `or` of a chain do not mix (`(monochrome) or (color) and (grid)` is
`not all`; `(a) or (b) or (c)` parses). In the range form the name stands
bare — a `min-`/`max-` name there, or a `==` or `=<` where one operator
stands, keeps the group as written and false.

One deviation is deliberate: a `calc()` value keeps the source's text where
Chromium re-serialises the calc's own operands (`calc(100px + 2em)` reads
`calc(2em + 100px)`). That engine is not this one's to ask; the answers are
the same either way.

## Verification

The grammar probe `tools/computed/1234-media-query-grammar-probe.py` asks 80
queries through six doors — `matchMedia` matches and `media`, a sheet's
`media` list, an `@media` rule's own `media`, and the rule's hold as the
cascade paints it and as `getComputedStyle` reads it:

```
python3 tools/computed/1234-media-query-grammar-probe.py --references
```

548 answers; 545 agree with Chromium 158, and the 3 that differ are the calc
serialisation above. The old binary disagreed on 294 of the same cells.

The suite pins the table, the serialisation and both sheet doors:

```
make -j2 suite SUITE=a_media_query_that_does_not_parse_is_not_all
```

`one_suite: 1 suite(s) passed`. All 1099 engine suites pass
(`make -j2 test`), and the focused suite passes alone under the sanitizer
build (`make -j2 asan-suite SUITE=a_media_query_that_does_not_parse_is_not_all`).

Still open beside it: a `MediaList` reads its items through
`media_alternatives`, which drops an empty alternative — for
`screen, , print` the list's `mediaText` reads `screen, not all, print` (the
row's law, pinned) but `length` reads 2 and `item(1)` reads `print`; whether
Chromium counts the `not all` hole as an item was not measured, and the row's
serialisation ask does not turn on it.

Finding: `docs/findings/1234-a-media-query-that-does-not-parse-was-read-matched-and-serialised-as-it-stood.md`.
Task: `docs/tasks/915-a-malformed-media-query-matches.md`.
