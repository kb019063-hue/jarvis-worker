# Phase 1735: a `<symbol>` without a `viewBox` takes the instance's user space

This is the last line of
[task 1703](../tasks/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md),
the one Phase 1703 wrote as "unwritten rather than unknown". It is recorded as
[finding 1735](../findings/1735-the-symbol-without-a-viewbox-was-unwritten.md).

## What was unwritten

Phase 1703 handed the painter's viewport to the cascade, so a stylesheet's
`stroke-width: 50%` inside a `<use>` instance resolves against the instance's
own viewport. Its suite pinned two arrangements: a `<symbol viewBox="0 0 20
20">` instanced at 20×20, and a `<use>` of an `<svg width="10" height="10">`
resized to 40×40. The third was left unwritten — a `<symbol>` with **no
`viewBox`** at all:

```
<symbol id="sym"><rect x="10" y="10" width="4" height="4"/></symbol>
<use href="#sym" x="10" y="10" width="40" height="40"/>
```

SVG 2 makes the instance's `width`/`height` that symbol's viewport, and with
no `viewBox` there is nothing to scale: the children draw in a 40×40 user
space, 1:1, whose normalised diagonal is 40, so `50%` is 20 units. Before
Phase 1703 the cascade answered the root's 101.823 for this arrangement,
because the DOM walk found the root `<svg>` — the symbol is neither an `<svg>`
nor an ancestor the painter's viewport.

## What this phase did

**Nothing in the engine.** Measuring first: after Phase 1703 the painter's
`ref_w`/`ref_h` at a symbol instance's children *are* the instance's
`width`/`height` (`sym_ref_w`/`sym_ref_h`, set from the `<use>` when the symbol
has no `viewBox`), so `render_element`'s basis is 40×40 and the rule already
answers correctly. What was missing was the proof and the pin, and this phase
is those. The suite fails when the painter's basis is withheld — that is, on
the arrangement as it stood before Phase 1703 — at its first discriminating
pixel, and passes now.

## How it was verified

**`tests/suites/1735-a-symbol-without-a-viewbox-takes-the-instances-user-space.cpp`**,
five documents, measured by painting in a 120×80 root viewport (diagonal
101.823):

1. the symbol instanced 40×40, whose 20-unit band is device [10, 34] against
   the root's [-0.5, 44.5] — device x=38 is ink only under the root's basis,
   and x=20 is ink under both, as the control;
2. the same document with the length written as an **attribute**, compared
   pixel for pixel down the whole row — the two doors agree, as they must;
3. a non-uniform instance, 60×40: still 1:1 (no `viewBox`, no scaling), whose
   diagonal is 50.99 and whose 25.49-unit band reaches device 36.75, not the
   root basis's 54;
4. a `<use>` with **no** `width`/`height`, whose symbol viewport is the
   parent's own 120×80 — 50.91 units, device [4.54, 59.46], which a
   "zero-size instance" answer would paint nothing of;
5. and a `50%` on a `<g>` inside the symbol, inherited by the rect, resolved
   against the instance's basis too.

All 23 SVG suites pass, and `make reftests` reads its ledger exactly (502
pairs, 373 agree, 129 recorded, 0 ungraded) — nothing painted differently,
which is the point.

## The lot claimed this twice

Pull request #1734, written in the same lot and earlier in it, claimed the same
task row and reached the same conclusion — a `<symbol>` with no `viewBox`
already takes the instance's user space, no engine change. Its phase closes
task 1703's "Still open" note and strikes the `AGENTS.md` row; that is the
honest place for the closure, since it got there first, so this phase does not
touch either file and stays out of its way in the conflict check. What it adds
is a second, independent witness, measured on a different basis: a 120×80 root
viewport instead of a square one, a non-uniform 60×40 instance, a `<use>` with
no `width`/`height` at all, and the attribute door compared with the stylesheet
door down a whole row. A regression that both suites would have to agree with
cannot pass them both by agreeing with itself.

## What is still open

- A `<symbol>` **without** `viewBox` whose instance is **clipped** to the
  instance viewport (`overflow: hidden` on a symbol is the initial value), and
  how a child painted outside that box is cut: the painter's basis is right,
  but the clip is a separate question this suite does not ask.
- `getComputedStyle` still answers a percentage as written, as it does
  everywhere in this family; no script-facing reader is graded here.
