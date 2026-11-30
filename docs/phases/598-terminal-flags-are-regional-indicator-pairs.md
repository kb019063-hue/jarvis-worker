# Phase 598 — terminal flags are regional-indicator pairs

Task: the regional-indicator clause of **Terminal viewport clipping and ink**:
flag pairs were drawn as separate terminal cells; finding 598; agent Tern.

## The missing rule

Phase 241 changed a terminal cell from a byte into a UTF-8 grapheme cluster,
but its cluster predicate implemented only marks, variation selectors, zero
width joiners and emoji modifiers. Its comment said that a regional indicator
paired with one other; no regional-indicator branch existed.

That omission is visible at either viewport edge. The Ghana flag `🇬🇭` is two
Regional_Indicator scalars, each narrow in the generated terminal-width table.
In a five-column row, `ABCD🇬🇭` therefore drew the first indicator in the final
column and discarded the second. A terminal should receive one two-column flag
cluster there, which cannot fit and must be discarded whole.

## The state and the width

`TerminalRenderer` now recognizes U+1F1E6–U+1F1FF and carries the length of the
uninterrupted regional-indicator run while decoding text. UAX #29 GB12/GB13
join the next indicator only when that length is odd. The count survives the
boundary after a completed pair, so four indicators become `RI RI / RI RI`;
a non-indicator resets it. This is deliberately parity, not “join every RI
that follows an RI,” which would turn a row of flags into one unbounded cell.

A paired flag has a width rule of its own. An individual RI remains one column,
as the width table says, while a cluster beginning with two RIs is two columns.
Both placement and the public `cluster_width()` ask that completed-cluster
rule. Placement previously used the mutable “previous code point” from cluster
parsing; that happened to be the last extension, not necessarily the cluster's
base. Using `cluster_width(cluster)` also preserves a wide base followed by a
variation selector as a two-column cluster.

The existing all-or-nothing clipping rule then applies without a flag-specific
branch: a two-column flag beginning in the final column is omitted, and its two
columns still advance the following character's measured position. The same
is true to the left of the viewport.

## Independent checks

`tests/suites/598-terminal-flags-are-regional-indicator-pairs.cpp` checks:

- one regional indicator is width 1 and the Ghana and United States pairs are
  width 2;
- a wide base plus VS16 advances by the completed cluster's width;
- four RIs pair by parity rather than becoming four cells or one cluster;
- flags are discarded whole at both viewport edges.

The public-ANSI verifier gained three hand-written grids. Its Python decoder
has an independent RI range/parity rule and independently assigns two columns
to a pair. The unchanged renderer scored **31/34**: all 31 old grids passed and
all three new flag grids failed. The fixed renderer scores **34/34**, including
the pre-existing rectangle and image controls.

After merging current `main`, `make test` passes **637 engine suites** and the
cross-origin Window/Location binary passes **114 checks**. The isolated Phase
598 suite and all 34 ANSI grids also pass under ASan/UBSan.
`python3 tools/ci/check_suites.py` and the ANSI verifier self-test pass.

The remaining required local gates pass on that integrated tree: HTML
**1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**, XML
**1718/1718**, WPT **9570/9824** with only listed failures, 6,000/6,000 corrected
HTML differential trees, XML differential/round-trip with **0 differences**,
and every parser, pipeline, XML, media, color and Brotli fuzz batch clean.

## Still open

This phase implements only the row's regional-indicator clause. Ambiguous-width
mode, Hangul and Indic grapheme classes, and other sequences requiring the full
UAX #29 property table remain open, as do the row's unrelated terminal-output,
input, pixel-clipping, rounded-corner, shadow-blur and focus-order clauses.
