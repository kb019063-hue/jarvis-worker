# Finding 1234 — a media query that does not parse was read, matched and serialised as it stood

The task's table: `screen and`, `and`, `not not screen`, `screen screen`,
`not`, `only` — queries that are not one by Media Queries 4 §3.1's grammar —
all matched here. `matchMedia("screen and").matches` was true, a
`<style media="screen and">` applied as `getComputedStyle` read it and as
painted, and `@media screen and { … }` applied too; Chromium 158 answers
`not all` — false, and the text read back `not all` — for every one of
them, in `matchMedia`, in a sheet's `media` list and in an `@media` rule
alike. The list's reader trusted a parse that never happened: a dangling
`and`, a repeated modifier, a second media type, and the `or` of the type
form all stood where a query was wanted and the reader answered as if the
words it understood were the whole of it.

The canonical serialisation the row names beside it: a query that does
parse read back as the source wrote it, not as the browser writes it.
`SCREEN` read `SCREEN` where Chromium reads `screen`, `SCREEN, PRINT` kept
its capitals where Chromium reads `screen, print`, `all and
(min-width: 100px)` kept its `all` where Chromium reads
`(min-width: 100px)`, `(aspect-ratio: 4/3)` kept its tight solidus where
Chromium reads `(aspect-ratio: 4 / 3)`, `(width>=768px)` its tight
operators where Chromium spaces them. A feature the parser does not know —
`(BOGUS-FEATURE: 3px)`, `( MIN-WIDTH : 100xx )`, `(width: 800 px)`,
`(grid: 2)`, `(100px <= width <= 200px)`, `(width == 800px)` — is kept as
the source wrote it, capitals and inner spacing and all, the way Chromium
keeps it, and so is a `calc()` value: the browser re-serialises the calc's
own operands (`calc(100px + 2em)` reads `calc(2em + 100px)`), and that
engine is not this one's to ask.

Phase 1234 moves the one evaluator the object model already had
(`matchMedia`'s, Phase 949) into the CSS layer beside the parser, as
`media_query_text_matches`, and points every reader at it: `matchMedia`,
a sheet's `media` list, an `@media` rule in the cascade that paints and
the one behind `getComputedStyle`, and the canonical text all ask the same
grammar now, so a rule the object model reads cannot hold where the
cascade that paints refuses it, nor the reverse. The text of a query is
read once, canonically: a query that does not parse reads `not all` where
it stood (`screen, , print` reads `screen, not all, print`), a type
lowercases, `all` drops where features follow it, a known feature
re-serialises its name and its value, and a `not` before a condition is
the whole condition — nothing may follow it (`not (color) or (color)` is
`not all`, where a reader that negates only the first group would answer
the `or`). The `and` and `or` of a condition chain do not mix:
`(monochrome) or (color) and (grid)` is `not all`, and `(a) or (b) or (c)`
parses. In the range form the name stands bare — a `min-`/`max-` name
there, or a `==` or `=<` where one operator stands, is kept as written and
false, as Chromium keeps it.

Measured against Chromium 158.0.0 through the grammar probe
(`tools/computed/1234-media-query-grammar-probe.py`, 80 queries through six
doors): 545 of the 548 cells agree, and the three that do not are the calc
serialisation above, kept as written on purpose; the landing watch's trial
graded 50/50 against Chromium 158. Every engine suite of the tree this
lands in passes — the serialiser suite the lot of #1244 added among them,
whose laws (a comment is whitespace, a list that is nothing at all reads
back nothing, a hole is an item that reads `not all`, a `not`-condition's
group reads the way any group reads) live in the same canonicaliser now.
