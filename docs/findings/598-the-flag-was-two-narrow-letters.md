# Finding 598 — the flag was two narrow letters

Phase 598. Status: **fixed for regional-indicator pairs.**

## Finding

The terminal grapheme code documented a rule it did not contain:

> a regional indicator pairs with one other

`extends_cluster()` had branches for variation selectors, zero-width code
points, ZWJ sequences and skin-tone modifiers, then returned false. U+1F1E6–
U+1F1FF never appeared. `🇬🇭` was therefore two narrow cells, not one flag.

The missing boundary rule and the missing width rule are separate. Adding only
“RI followed by RI extends” would join every indicator in an uninterrupted run.
Adding only width 2 to each RI would make a lone indicator wide and still leave
two cells per flag. UAX #29 GB12/GB13 require state: join at odd parity, break
at even parity. The completed pair, not either scalar, is what occupies two
terminal columns.

## The edge exposed both halves

A full row can hide the defect: two one-column indicators and one two-column
flag both advance by two. Clipping makes the representation observable.
`ABCD🇬🇭X` in five columns used to emit `ABCD🇬`; after the fix the flag cannot
fit, is omitted whole, and the row is `ABCD `. Four indicators in three columns
used to emit three separate indicators. They now form two pairs: the first flag
fits and the second is omitted, leaving the third column blank.

That is why the conformance fixture checks decoded cells, not only plain text.
Its Python side reads the public ANSI stream, pairs RIs independently, and
expands a flag cluster into one visible cell plus its continuation column. All
three new grids fail on the old renderer while all 31 prior grids remain green.

## A mutable code point was not a cluster width

The text walk mutated its `base` variable for every extension and then used
that variable to advance the column. The object written into the grid took its
width from `cluster_width(cluster)`, so parsing and placement could disagree.
A wide `日` followed by VS16 was placed as width 2 but advanced as width 1; the
next character landed in the continuation cell and disappeared from ANSI
output.

Phase 598 asks the completed cluster for its width in both places. For a normal
cluster that means the first scalar's generated UAX #11 width; for two regional
indicators it means two columns. Parsing state decides boundaries, while the
cluster value decides width.

## Guardrail

Regional-indicator handling must be tested with an even run and at an edge.
One isolated flag in unconstrained text proves neither parity nor width: the
wrong representation advances by the same total. Keep the 31 old terminal
grids and the rectangle/image controls alongside the three flag grids.

The full UAX #29 class table is not claimed. This finding closes adjacent
regional-indicator flags only; Hangul, Indic conjuncts and other unimplemented
grapheme rules remain explicit in the task row.
