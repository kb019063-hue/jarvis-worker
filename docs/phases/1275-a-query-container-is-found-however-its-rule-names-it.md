# Phase 1275: a query container is found however its rule names it, and both readers read it alike

Since Phase 845 a container rule is read twice: by the cascade layout and
paint use (`src/css/StyleResolver.cpp`) and by the one behind
`getComputedStyle` (`src/js/DomStyleBindings.cpp`). The task's table,
measured 6 December 2026, had the two answering differently — a container
named by a class or a type selector found nothing in the first reader, the
range syntax and the `container` shorthand were read by the first only, and
a width in percent or `auto` was read by neither — so a script was told of a
colour that was not on the page, or the other way round. By 19 December the
second reader had gained the range syntax and the shorthand (its
`container_rule_evaluates` reads the prelude "by the same parser the cascade
uses"); what stood wrong is the first reader's container finding and, in
both readers, a width that is not a plain length. The nine rows of the
table, painted and `getComputedStyle` alike, read as one browser now; the
two negatives the widths bring with them — a percentage of a narrower
parent, a too-narrow class-named box — stay unapplied.

The first reader's fast path is the #820 nest's: `fast_container_type`,
`fast_container_names` and `fast_width_px` looked through the author sheets
for a rule whose selector carries the element's id (or its `style`
attribute) and never asked the selectors themselves — that is how a nest of
fourteen `div`s came down from more than twenty seconds to 0.01s, and it is
why a class, a type selector or any other way of naming the container found
nothing. Each rule's selectors are now asked in two steps: the id quick
answer first (the #820 case is answered exactly as before, one compare per
selector), and what that cannot say — a class, a compound, the rest — the
matcher says. `fast_container_type` and its kin take the element as a
`shared_ptr` now, which is what the matcher asks for and what both walkers
had in hand all along.

A width that is not a plain length resolves as the row says, in both
readers and by the same rule: a percentage of the containing block's own
inline size, and `auto` — that width itself — are read up the tree, the
initial containing block being the viewport. `auto` is the containing
block's width: the box's own horizontal decoration is not subtracted from
it, which the row's cases do not exercise (a decorated box would want the
box model one day). The chain is the fast reader's own declaration scan
(id quick answer, then the matcher) and the DOM reader's `compute_block`
blocks, so each reader resolves against what it already reads. A container
of `width: 500px` answers exactly as Phase 845's suite holds; one of
`width: 50%` in a 300px parent is 150px wide and the query above 400px does
not match it, as Chromium 158 keeps.

`tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`
asks both readers the same thirteen pages — the row's rows, the range
queries, the shorthand, the widths, and the nearest container over a farther
id-named one (the old quick answer read the wrong box there) — and the two
negatives, each reader keeping its own floor (painted `#222222` from the UA
body colour, the script's `rgb(0, 0, 0)`). The trial of the phase
(`tools/watch/try.sh`, `/tmp/trial/i1275.html`, main's binary at `0af84ba`)
reads `mended 2, LOST 0` over its thirteen script lines — the two mended are
the widths, `percent` and `auto`, where main told the script `rgb(0, 0, 0)`
of a colour the browser has. The painted half of the row is the suite's
`resolve_style` readings (the trial's harness speaks script alone).

The find tool (finding 1275): the row's own repro told both halves apart —
`--dump-paint` and `--run-script` on one page disagreeing meant the two
cascades disagreed, and the table's columns named which reader owed which
row. The `fast_*` comment itself held the confession ("we will
conservatively assume that if there's only one id selector and it matches
el's id, it's a match… sufficient for the test suite"), and the second
reader's `compute_block` walk showed the width question was one both
readers read from their own declarations — so the mend is one rule stated
twice, at the two doors.

`AGENTS.md` was 77,476 bytes before the row's strike: under the 80,000-byte
budget, so the row is struck through and this row's row says where it was
done, unlike the ones whose strikes waited for room.
