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
(`evaluate_media_query` in `src/js/DomBindings.cpp` becomes a thin wrapper
that supplies the page's own window and device, exactly as it did), a
sheet's `media` list and an `@media` rule in the cascade that paints and the
one behind `getComputedStyle`, and the canonical text. A rule the object
model reads cannot hold where the cascade that paints refuses it, nor the
reverse. `CssParser::parse_single_media_query` and the layout sheet's
`MediaQuery::matches` (`include/litebird/css/StyleSheet.hpp`) answer through
the same function, and the function is not rewritten: it moved with
#1197's frame work in it — the device size is the root ancestor viewport (a
frame's device is the top-level browsing context's), the hover answer rides
beside it, and the window is the page's own, exactly as the object model's
evaluator answered before the move.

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
the same either way. The canonical text is one for every door: the
serialiser the object model had (`serialize_media_query_list`, beside the
evaluator it served) reads through `canonical_media_text` now, and the
laws the lot of #1244 measured — a comment is whitespace, a string's own
`/*` is the string's, a list that is nothing at all reads back nothing and
has no items, a hole where an alternative stood is an item that reads
`not all`, a `not`-condition's group reads the way any group reads — live
in the same place beside the parser.

## Verification

The grammar probe `tools/computed/1234-media-query-grammar-probe.py` asks 80
queries through six doors — `matchMedia` matches and `media`, a sheet's
`media` list, an `@media` rule's own `media`, and the rule's hold as the
cascade paints it and as `getComputedStyle` reads it:

```
python3 tools/computed/1234-media-query-grammar-probe.py --references
```

548 answers; 545 agree with Chromium 158, and the 3 that differ are the calc
serialisation above. The old binary disagreed on 294 of the same cells. The
landing watch's own trial of this phase graded 50/50 against Chromium 158
(`mended 20, LOST 0`).

The suite pins the table, the serialisation and both sheet doors:

```
make -j2 suite SUITE=a_media_query_that_does_not_parse_is_not_all
```

`one_suite: 1 suite(s) passed`. Every engine suite passes (`make -j2 test`;
1,125 of them on the tree this phase lands in, the serialiser suite #1244 of
the lot that landed beside it among them), and the focused suite passes
alone under the sanitizer build
(`make -j2 asan-suite SUITE=a_media_query_that_does_not_parse_is_not_all`).

Nothing of the row stays open: the calc serialisation above is the one
deviation, and it is a decision the finding carries, not a piece of work.

Finding: `docs/findings/1234-a-media-query-that-does-not-parse-was-read-matched-and-serialised-as-it-stood.md`.
Task: `docs/tasks/915-a-malformed-media-query-matches.md`.
