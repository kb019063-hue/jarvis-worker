# Finding 900: `text-indent` was read and never laid

The property reached `getComputedStyle` and stopped there. `main` at
`966c74d` (the task's own table, 7 December 2026): in a block 400px wide,
`text-indent: 44px` read back `44px` and the first line started at x 0;
`10%` read `10%` and started at 0; `calc(10% + 4px)` read itself and started
at 0. Three doors, one wall behind all of them.

**The wall was a missing field.** `ComputedStyle`
(`include/litebird/css/StyleResolver.hpp`) has a member for every property
layout reads — `text_align` beside `line_height` beside `direction` — and
had none for `text-indent`. The cascade's `apply_longhand` had no branch for
it either, so even the declaration that reached the resolver was dropped on
the floor: the value survived only in the declaration map the read-back
path answers from. Two consequences followed without anything looking
wrong: `resolve_style`'s parent copy had no line to copy (the property is
inherited, CSS Text 3 §2.1), and
`ComputedStylePool::inherited_only` — the copy that builds the anonymous
block around a run of inline content, which is the box whose inline
formatting context lays that run's first line — could not have carried it
if it had wanted to. The last door was `layout_inline_formatting_context`:
`float current_x = 0.0f;`, every first line of every block, forever.

**The share and its sentinel.** When this phase was written, every
percentage in `ComputedStyle` kept `-1` for "not a percentage" and resolved
in `LayoutBox::resolve_percentages` with `if (percent < 0.0f) return;` —
a sentinel that cannot hold a negative share, which is the row "row 6:
`margin-left: -5%` is 0": a share below zero read as "none" and was
dropped. `text-indent` is the property where a negative share is ordinary —
hanging the first line out of the margin is the classic use — so the fields
were first given a flag of their own to tell "no share" from "a share below
zero". While the phase was in the sandbox Phase 892 (#892, merged the same
day) replaced the `-1` sentinel across the box lengths with `kNoPercent`
(minus infinity, which no parsed percentage can be) and made
`resolve_percentages` ask each property whether its result may go below
zero; the three `text-indent` fields ride that scheme now. The share is
not resolved in `resolve_percentages` at all: a percentage of `text-indent`
is of the block's own inline-axis inner size (CSS Text 3, `text-indent`),
which is not named until the block breaks its lines, so
`layout_inline_formatting_context` resolves it there — the landing
session's reference run against Chromium 158 caught the first version
using the containing block's width, where `10%` of a 400px block in an
800px body is 40 and that version laid 80. The suite's `-5%` case (−20 in
the 400px block) is the assertion the design point is load-bearing either
way: the `-1` scheme fails it.

**What the fix does not touch.** The read-back still answers `10%` and
`calc(10% + 4px)` as written — that path reads declarations, not
`ComputedStyle`, and this phase changed no answer of it. And the indent is
added to `current_x`, the x this engine accumulates a line from: measured
for LTR, unmeasured for `rtl`, where the content edge the line starts at is
the other one (the phase write-up's "Still open" keeps that list).

Verified: `make suite SUITE=tests/suites/900-text-indent-moves-the-first-line.cpp`
→ `1 suite(s) passed`; the same suite against the one line reverted ends on
signal 6 at its first assertion; `make -j2 test` → all 871 suites pass; and
the landing session's reference run against Chromium 158 — 30 measures on
one page, 22 wrong on `main` — put the mended version at the numbers the
references paint (18 of the 22 right as first written, the share's basis
and the later anonymous block mended from that run).
