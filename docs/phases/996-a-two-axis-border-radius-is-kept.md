# Phase 996: two radii on every corner

`border-radius: 50% / 25%` is not a value this engine could hold. The grammar under
a corner was one `<length>` — a percentage got in through the width door only — and
the shorthand's expander refused any value with a slash in it:

```
    if (name == "border-radius" && lower.find('/') != std::string::npos) return false;
```

so the declaration was **dropped by every door**: `setProperty`, `cssText`, the
`style` attribute, and `insertRule`, where the declaration is deleted from the rule
(`x { }`) rather than merely failing to read back. `getComputedStyle` then answered
`0px`, which is a different claim from "this is not supported": a page that writes a
pill button the elliptical way got a square box and a script that asked was told the
radius was zero. Finding 973 measured it at **402 of its 1,081 answers**.

## What a corner is

CSS Backgrounds 3 §5.3 gives each corner **two** radii, a horizontal one and a
vertical one, and the shorthand two lists of one to four `<length-percentage>`s:
the horizontal radii before the slash, the vertical ones after it, each list given
to the four corners as `margin` gives its sides. So

| written | the four corners, read as longhands |
| :--- | :--- |
| `border-radius: 10px / 20px` | `border-top-left-radius: 10px 20px` (and three more) |
| `border-radius: 1px 2px / 3px 4px` | `1px 3px`, `2px 4px`, `1px 3px`, `2px 4px` |
| `border-radius: 10px / 10px` | `10px` — one value, because the two lists agree |

A corner whose two radii agree is **written back as one value** (`50% 50%` is
`50%`), which is what jsdom 31.0.0 and Chromium 158.0.0 both answer of the longhand;
a pair of one value is still a pair of two when it is set, and `border-top-left-radius:
10px` is a circle.

## The change

Three pieces, in `src/js/DomStyleBindings.cpp`:

- **a grammar for the corner**: `ValueKind::RadiusPair` is `<length-percentage>{1,2}`,
  a length or a percentage for each axis, one value for both, neither negative; the
  two are folded into one text when they agree. A static `calc()` folds as every
  other length does (`calc(1px + 2px)` is `calc(3px)`), a `var()` is kept as it was
  written, and three components, a bare number or a negative radius refuse the whole
  declaration — as both references refuse it;
- **the shorthand's expander** splits on the one slash and gives each corner its
  pair; a second slash, an empty list or a list of more than four values is refused;
- **the serialiser** takes the four longhands apart again into the two lists, writes
  each in the shortest form that round-trips, and writes the vertical list only when
  it differs from the horizontal one. A shorthand whose four longhands were set one
  at a time is still a shorthand here (both references reassemble it), while one
  with a single corner set answers `''` — which the engine already did and keeps.

`src/css/StyleResolver.cpp` keeps the two lists too: the resolver's expansion of
`border-radius` used to take `tokens[0]` and throw the rest away, so a stylesheet
lost the vertical radii before any script could ask. It now emits the four longhands
with their pairs and keeps the first horizontal radius as the shorthand's own value,
which is the one radius the renderer paints — the paint path is unchanged by this
phase, deliberately: the ellipse is a *declaration* this engine can now hold and read
back, and painting it is not this row.

## The measurement

`make diff-values`, 200 cases:

```
before   200 cases, 4626 graded answers, 0 excluded, 602 disagreements
after    200 cases, 4626 graded answers, 0 excluded, 200 disagreements
```

The 402 that go are exactly this row: `radius-slash` (51), `radius-slash-four` (58),
`radius-longhand-two` (64), `radius-slash-csstext` (68), `radius-slash-attribute`
(56), `radius-slash-rule` (60) and `radius-slash-computed` (45). The ledger
`tests/computed/values-ledger.txt` was rewritten by `make diff-values-write` (602
lines to 200) and a plain run is exact against it. `make diff-values-mutation`:
200 cases perturbed, the engine's answer moved in 200, and 0 moved nothing.

The four differentials that share this code were checked against their own ledgers
and are exact: `diff-computed` (13), `diff-style-api` (7), `diff-declarations` (7).

## What it does not do

The three causes finding 973 counted are now one. The unclosed `calc(` (200 answers)
stays: the specification is on this engine's side and a line may not leave the
ledger by deciding the engine was right.

## Where it runs

`make diff-values`, `make diff-values-write`, `make diff-values-mutation`,
`make values-selftest`; the suite
`tests/suites/996-a-two-axis-border-radius-is-kept.cpp` reads every door and both
computed values.
