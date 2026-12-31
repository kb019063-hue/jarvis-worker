# Finding 1496 — the emergency's pieces were as unbreakable as the word

## What was asked

The row's sentence: "`overflow-wrap: break-word` still does not break …
because the computed style keeps neither `normal` nor `break-word`". The
premise: store the value and open Phase 1216's emergency for it — `anywhere`
already breaks, and the two values are the same emergency (CSS Text 4 §5.5).

## What the oracle found instead

Storing the value and opening the emergency changed nothing: the debug run
showed the word splitting into its character units and the box still one line
tall. The pieces the emergency makes carry the element's computed style —
shared, and saying `break-word` does not make text breakable — so the wrap
test refused them all: not a space, not atomic, no `break-all`, no
`anywhere`. Each character overflowed on the same line, and the box ended as
one line of the whole word again. `anywhere` never met this because its own
flag makes every piece breakable.

So the emergency needs a second half: the break it makes is a soft wrap
opportunity, and the pieces carry a per-item mark (`emergency_breakable`) —
they wrap like words of their own and are no unbroken run. With it, `abcd
efgh` in a 19.28px box is ab|cd|ef|gh (four lines, 80px), Chromium's own
answer; without it the same box answers two overflowing lines, 40px.

## What the oracle confirmed

The value has no part in the min-content sizing. A zero-width float holding
`host` under `break-word` is 38.53x20 — the whole word — where `anywhere`
gives 9.64x80: the float's shrink-to-fit keeps the word whole under
`break-word` and takes the character under `anywhere` (CSS Text 4 §5.5's
"considered for min-content sizing" is `anywhere`'s alone). The row's
zero-width float piece, still open when Phase 1462 was written, is already on
main: `f1` answers 9.63x80 beside Chromium's 9.64x80 with no change here.

A `word-break: break-word` — the engine maps it to the eager `break-all`
split — answered Chromium's height on every case probed, including one where
the two values' characters sit differently; the suite pins none of that
distribution, and the alias stays where it was. `word-wrap` parses to the
same place as `overflow-wrap`, and `getComputedStyle` echoes `break-word`
through the declared value it already kept.

## What the oracle excluded

One measurement trap, twice bitten now: a page whose early cases are floats
lets the floats' overhang reach into the line boxes of the cases below them,
in both engines, and the answers stop being comparable case by case — the
first probe read `abcdefghij` under `anywhere` as four lines in Chromium and
two in the engine, and both were right about their own page. The suite's
float case stands inside a 100px-tall wrapper of its own, and the rest of the
page starts below it.
