# A logical margin and a logical padding compute no physical partner

**A logical margin and a logical padding compute no physical partner** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

Phase 789 gave the four logical insets their physical partners: `inset-block-start: 7px`
computes `top: 7px`, as both references do. It did not give them to the margins and paddings,
which CSS Logical Properties 1 §2.2 makes the same kind of declaration: `margin-block-start: 12pt`
is `margin-top: 16px`, and this engine answers `margin-top: 0px` — the initial value, because
nothing ever wrote one. Phase 806's differential found 84 answers of this shape over four
properties (`margin-block-start`, `margin-inline-start`, `padding-block-start/end`,
`padding-inline-start`) and every length in its vocabulary, and both references agree on all 84.

**Still open:** The mapping of each logical longhand onto its physical partner, and of the physical
declaration onto the logical one (`src/js/DomStyleBindings.cpp` has the second half for the insets
at line 4964, and the four-name table at line 395 for the first; the margin and padding tables have
neither). A writing mode changes which physical property a block axis names, and Phase 789 wrote
down why the horizontal case is decided without one.

## Files

`src/js/DomStyleBindings.cpp` (`resolved()`, `property_rules()`, the logical tables),
`tests/suites/789-logical-insets-compute-their-physical-partners.cpp`

## Described in

CSS Logical Properties 1 §2.2,
`docs/phases/789-logical-insets-compute-their-physical-partners.md`,
`docs/findings/806-what-three-implementations-answer.md` (cause 1)

## Note

`python3 tools/computed/diff_computed.py --count 200 --verbose | grep -c "margin-block-start"`
is the line count this row is measured by; fixing it should empty the `logical` rows of
`tests/computed/ledger.txt`, and the run fails until those lines are deleted.
