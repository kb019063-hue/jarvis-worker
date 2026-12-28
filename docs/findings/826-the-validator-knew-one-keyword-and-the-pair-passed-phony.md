# Finding 826 — the validator knew one keyword, and the pair passed phony

Status: **resolved** by Phase 826
(`docs/phases/826-a-background-position-size-and-repeat-are-per-layer.md`):
the three longhands are per-layer lists and the shorthand reads each
layer's position, size and repeat. Two things the phase found while writing
it.

## The finding, first part: the validator's grammar was narrower than the resolver's

Declarations pass two grammars on the way to paint: the CSS parser's
parse-time keyword validator, and the style resolver's value parser. The
validator's table listed `background-repeat` as one keyword —
`{"repeat", "repeat-x", "repeat-y", "no-repeat", "space", "round"}` — so
`background-repeat: no-repeat,no-repeat,no-repeat` was dropped at parse
time and never reached the resolver, whose per-layer list grammar would
have accepted it. The failure is silent: the declaration is gone before
any resolver code runs, and a debug print inside the longhand handler
prints nothing. The validator already special-cased the list properties it
knew (`background-clip`, `background-origin`); repeat was simply not on
that list. The rule is repo-level: **a property with a list grammar must
be a list in both grammars, and the parse-time validator's lists are a
hand-maintained set — adding a list grammar to the resolver means adding
the property to the validator's list set in the same change.** The mid-
phase symptom to remember: the longhand handler's own debug print never
fires.

## The finding, second part: the pair that passed phony

`scroll-positioned-multiple-background-images.html` left the ledger in
Phase 808 as "fixed". It was not fixed — it had stopped mattering. The
pair's reference bakes in a 60px scroll its test page asks for with a
script the reftest harness never runs; the engine painted both of the
page's layers at the first layer's position (the comma list was parsed
into one value), which put the green tile exactly where the scroll would
have — and the pair agreed, for the wrong reason. Phase 826 honours the
second layer's `0 60px`, the honest static render shows the green tile
where the unscrolled page says it belongs, and the pair disagrees again.
The mend is the ledger, not a revert: the pair is recorded debt now, and
it can leave the ledger only when the engine scrolls (or the harness runs
the page's script). A pass whose mechanism you cannot name is not a pass —
the same lesson finding 808's black-canvas pairs taught, seen from the
other side: there the failure was real and the fix real; here the pass was
real-looking and the mechanism phony.

## The finding, third part: all-or-nothing over a grammar the engine does not own

The first draft made the shorthand all-or-nothing over every token it
could not place, and the landing session sent it back: declarations that
`main` painted now painted nothing — a length in any unit but px and %
(`1em 2em`, `0 0 / 2rem`) failed the resolver's position grammar and
dropped the whole declaration; a three- or four-value position (`right 3px
center`) did the same; and `rgb(255 0 0 / 1) url(…)` lost everything
because the slash separator fired on the colour's own alpha slash. The
mend draws the line the engine actually owns: a component in a unit the
resolver reads (px, %, the unitless zero) is validated and its failure
drops the declaration; a length in any other unit, or a position of more
than two components, is left out of the pair entirely — the tile keeps its
default position, as it did before the pair was read — and the separator
is the first slash *outside parentheses*, so a colour's alpha slash stays
its own. The suite pins all three bounced classes.

## The fix

Phase 826, section 2. Verified by `make -j2 suite
SUITE=tests/suites/826-a-background-position-size-and-repeat-are-per-layer.cpp`
— it prints `PASSED`; pinning the emitter's per-layer position to entry 0
fails it at the first per-layer pixel, and the validator fix is what let
the repeat list reach the resolver at all (the mid-phase debug prints
showed the handler never running).

## What it still costs

`background-attachment` and `background-clip: text` remain row 52's;
gradient layers ignore position and size (they paint the clip box); the
shorthand reads its pieces in the common order — image, position, size,
repeat — and a position written after the size lands in the size bucket,
which the longhand validation then refuses, dropping the declaration
instead of misparsing it.
