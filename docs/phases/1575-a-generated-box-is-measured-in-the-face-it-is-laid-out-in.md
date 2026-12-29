# Phase 1575: a generated box is measured in the face it is laid out in

Finding 1305's remainder — the floated generated box's own rectangle —
under row 78
([task](../tasks/972-a-generated-box-is-always-an-inline-run.md),
[finding 1305](../findings/1305-a-floated-generated-box-is-bigger-than-its-text-should-make-it.md),
[finding 1575](../findings/1575-a-generated-box-is-measured-in-the-generic-serif.md)).
Phase 1305 laid the box out as its rule says and left its size unpinned:
the suite did not ask it, and the finding kept the one wrong number.

## What was wrong

`generated_used_size` (`src/js/DomStyleBindings.cpp`) answers a generated
box's used width and height by re-measuring its text from computed
strings, in a `GeneratedFont` it builds itself. Two of that setup's
answers were not the ones layout measures the same box by:

- The family. With nothing declaring a family anywhere, the computed
  readout answers the initial value, `"serif"`, and `measure_text`
  resolves that to the generic serif face. Layout's style for the
  generated box carries no family (empty) and measures in the default
  face. On the finding's page the floated `::before` read `10.6719px`
  wide here, `10.0781px` in Chromium 158 and from a real floated element
  of the same text. A 2×2 probe on the claim base (family `"serif"`/`""`
  × script `Latn`/`0`, all else the readout's own) read 10.67188,
  10.67188, 10.07812, 10.07812 — the family string is the whole
  difference. Where a family is declared — explicit `serif`,
  `monospace`, `sans-serif`, by stylesheet, inline style, shorthand or
  inheritance, and for `<code>` from the user-agent sheet — readout and
  layout already agreed to the fourth decimal.
- The line height. `line-height: normal` fell through to a flat
  fallback, `font.size * 1.25`. Layout takes the face's own metrics
  (`ComputedStyle::effective_line_height` →
  `FontRenderer::normal_line_height`, Phase 1198): 19px at 16px in the
  default face, 11px at 10px monospace. The fallback read 20px and
  12.5px on every face. A stated number or length was already right
  (`2` → 32px, `18px` → 18px).

## The fix

In `generated_used_size`'s font setup only
(`src/js/DomStyleBindings.cpp`):

- The computed family string is kept unless nothing declares a family
  on the way from the pseudo's own block through the originating
  element and its ancestors — longhand, `font` shorthand or `all` (via
  `declared_in`), author entries or the user-agent layer. `initial`
  stops the walk with none declared, as layout takes it;
  `inherit`/`unset` walk on; `revert` stops at the block's user-agent
  layer. With none declared the measurement takes the empty family
  layout uses, and the default face with it.
- `normal` line-height becomes
  `FontRenderer::instance().normal_line_height(size, weight, family,
  italic, 5)` — the face measurement layout calls, at the width class
  the readout's own measurements already use.

## Evidence

- Suite 1305
  (`tests/suites/1305-a-generated-box-is-laid-out-as-what-its-rule-says.cpp`)
  gains the rectangle pins: default face `10.0781px × 19px` (Chromium
  158's, from finding 1305), monospace 10px `12.041px × 11px`, explicit
  serif `10.6719px × 19px` (width unchanged — the generic face layout
  itself measures it in), pseudo `font-family: initial` over a
  monospace host `6.29883px × 11px`, stated `line-height: 18px` at
  `10.0781px × 18px`. On the claim base the same reads differ on every
  pin but the explicit-serif width (`10.6719px × 20px`, `12.041px ×
  12.5px`, `6.66992px × 12.5px`); the base binary's answers to the
  suite's own queries are the red evidence.
- CLI probes before/after (`getComputedStyle(host, '::before')`
  against a real floated control of the same text, font and float):
  default 10.6719×20 → 10.0781×19; monospace 10px height 12.5 → 11;
  sans-serif 10px height 12.5 → 11; explicit serif height 20 → 19 with
  the width standing; `<code>` (user-agent monospace) 19.2656×20 →
  19.2656×19; a family inherited from a grandparent, given by `font`
  shorthand, by stylesheet rule, `initial`/`revert` on the host and
  `inherit`/`unset`/`initial` on the pseudo — each at its control's
  numbers. `font-stretch` at 50% and `condensed` already agreed with
  their controls before and after.
- `make test`: **1340 engine suites + 114 cross-origin checks**, all
  passing.

## Still open

Nothing of finding 1305. Two neighbours the measurement exposed, not
claimed here: the generic serif face is not the default face in this
engine — an explicit `font-family: serif` measures wider than
Chromium's serif on both doors, layout's included (the
general-family-list row,
[task 656](../tasks/656-general-family-list-fallback.md)); and a
pseudo's own `font-family: revert` is answered by the computed readout
as the inherited family where layout rolls it to the initial value —
the readout's `revert` handling, unchanged.
