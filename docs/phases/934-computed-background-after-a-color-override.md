# Computed background after a color override

**Phase 934.** A computed `background` read of a supported single-layer shorthand
now composes its resolved longhands when the layer has a non-default component.
For example, after `background: url(x.png) red; background-color: blue`, it
returns `rgb(0, 0, 255) url("x.png") repeat scroll 0% 0% / auto padding-box border-box`.
The same read uses the winning repeat, attachment, position, size, boxes, image,
and color, including later longhand writes, importance, and inherited color.
Nothing about the declaration's stored text or layout is changed.

The two measured references do not agree on the exact shorthand: Chromium 158
returns the full string above, and jsdom 31 returns
`url("https://example.test/x.png") rgb(0, 0, 255)`. Both retain the winning
color and image. This phase uses Chromium's ordering for the supported slice;
`tools/computed/background_override_probe.py` prints the independent reference
and engine answers for 15 stylesheet cases after `make diff-computed`.

The implementation first asks the existing shorthand expander whether it can
interpret the original declaration, then obtains each longhand through the normal
computed read, so it does not invent a one-layer answer for an unsupported
multi-layer declaration. It only composes URL or none images and numeric two-part
positions; keyword positions and gradients retain the old fallback. It preserves
the prior color-only result when all the other components are defaults, and
also preserves the prior behavior when the expander cannot parse the shorthand.
This is intentionally not general background serialization.

## Verification

- `make -j2 suite SUITE=tests/suites/934-computed-background-color-override.cpp`
  covers stylesheet and inline declarations, different and same colors, winning
  and losing `!important`, a later repeat and attachment, inherited color,
  numeric position and size, currentcolor, image reset, mutation, and the
  unsupported multi-layer and gradient fallbacks.
- `make diff-computed`: 200 cases, 2,646 graded, 36 excluded, 13 disagreements;
  the ledger is exact, unchanged from the baseline. These two-reference corpus
  cases exclude reference disagreements and therefore do not grade the new exact
  shorthand string.
- `make diff-declarations`: 5,937 graded, 381 disagreements; `make
  diff-style-api`: 4,340 graded, 25 disagreements; `make diff-rules`: 7,718
  graded, 200 disagreements. All three ledgers are exact.

## Still open

Multi-layer values, gradients, keyword positions, shorthand reads built from
only longhands, and full color-only serialization are not fixed. An unsupported
multilayer declaration can still return its old stored text even after a color
changes; its component longhands are not all answered. CSS-wide shorthand
inheritance and `var()` expansion are not made general by this change. See the
updated task for the remaining work.
