# Finding 917: a logical inset was computed and never moved

The landing session's trial of eight boxes, 7 December 2026, `main` at
`966c74d`, against jsdom 31 and Chromium 158: `position: relative;
inset-block-start: 7px; inset-inline-start: 3px` read back `top: 7px;
left: 3px` — Phase 789 had done that much — and the box sat at (8, 8),
where static flow put it, instead of (11, 15), where the standard puts
it. Six of eight computed as the references; none of the six moved.

**The wall was a missing branch.** `ComputedStyle` had no field the
logical names could write: `apply_longhand` handled `top`, `right`,
`bottom` and `left` and fell through every `inset-block-start` — which
sat on the known-property list, so the declaration was kept, validated,
*and dropped*, answered only by the declaration map `getComputedStyle`
reads. Layout reads `has_top`/`top` through `used_insets`, and those
fields were never written. Two more doors stood behind the first:

**The two spellings were not one value.** `top: 9px;
inset-block-start: 2px` computed `top: 9px`. Both references say `2px`:
CSS Logical 1 §4 makes the logical property and its physical counterpart
aliases of one value, and the later declaration wins — which is what the
cascade does the moment both spellings write the same fields in order.
The read path had the rule already built for `margin-*` in Phase 809
(`cascade_order`, whichever applied last), and had not applied it to the
insets.

**The mapping stopped at `horizontal-tb`.** `writing-mode: vertical-rl;
inset-block-start: 7px; inset-inline-start: 3px` computed all four
`auto` here and `right: 7px; top: 3px` in jsdom — Phase 789 said
`horizontal-tb` only, and the engine had nowhere to read a mode from:
`ComputedStyle` did not carry one. The side a logical inset names is a
function of the mode and direction the element *ends up* with, so the
mode has to be part of the style, settled before the block's
declarations are applied.

**What the fix does not touch.** Layout still lays every writing mode
horizontal — a `vertical-rl` box moves the way the references move it
and its text does not turn. Logical `margin-*`/`padding-*` still do not
reach layout (Phase 809 measured the computed values only). The
read-back answers `inset-block-start` from the declaration map as it
did; only which declaration *wins* changed, and only to the references'
answer.

Verified: `make suite SUITE=tests/suites/917-logical-insets-move-the-box.cpp`
→ `1 suite(s) passed`; with both halves of the fix mutated out the run
ends on signal 6 at the first computed assertion; suites 781, 789, both
809s unchanged; `make -j2 test` → all 879 suites pass; conformance
1973/1973, js 1154/1158, dom 678/678, url 1188/1188.
