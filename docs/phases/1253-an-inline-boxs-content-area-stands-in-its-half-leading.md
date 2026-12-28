# Phase 1253: An inline box's content area stands in its half-leading

Row `docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md`
(the residue Phase 1212 left), [finding 1253](../findings/1253-the-content-area-stood-at-the-top-of-its-line.md).

## What was wrong

Phase 1212 gave an inline element the rectangle of its content area — the
face's ascent and descent, each rounded — but left it standing where the line
had put the fragment, at the **top** of the line box. CSS 2.1 §10.8.1 puts half
of the leading above the content area and half below it, so a span in a 30px
line stands 5px down its line and not at the line's top:

| `<span>one</span>` at `font: 16px monospace` | Chromium 158 | `main` (`96a5095`) | this head |
| :--- | ---: | ---: | ---: |
| in a 20px line | `y=0` | `0` | **0** |
| in a 30px line | `y=5` | `0` | **5** |
| in a 44px line | `y=12` | `0` | **12** |
| in a 12px line (negative leading) | `y=-4` | `0` | **-4** |
| in an 8px line | `y=-6` | `0` | **-5** (see below) |

The number the row's file gave — "a span in a 30px line is at `y=21`, this
engine leaves it at `12`" — is that `5` plus the 16px of the two lines above it
in the probe page; the offset from the line's top is the same quantity.

## What changed (`src/layout/LayoutTree.cpp`)

Two lines in the fragment pass, where the fragment's rectangle becomes the
content area:

```cpp
border_rect.y = std::floor(border_rect.y + (line.rect.height - content) / 2.0f);
```

The line box's height is the leading's basis and not the element's own
`line-height`: a span with `line-height: 30px` in a 12px div grows the line box
to 30, and Chromium centres it in the 30 it grew (Phase 1212's own case). The
edge is floored, as the browser floors it, and the floor is taken of the
finished coordinate — `9.5` in a line that starts at a whole pixel is `9`.

## The four landed suites, and why they had to move

The first draft of Phase 1212 withdrew exactly this change, because it makes an
inline's `y` read the host's face: CI's monospace has an **18px** content area
in a 20px line where this sandbox has **19**, so a box that stands at `0` here
stands at `1` there. Nothing in the landed suites may be written down for one
host, so the four that pinned an inline's `y` now measure the face first:

- `1156-an-absolutely-positioned-box-has-no-float` — a one-line probe span in
  the same page gives the content area; the offset is `floor((20 - area) / 2)`
  and it is taken off every `b.top` and `a.top` the cases compare.
- `1175-a-relative-floated-or-inline-box-is-moved-by-its-insets` — `spanOff`
  beside the `spanHt` it already measured, added to each inline expectation's
  `top` (a float's and an inline-block's are untouched: the rule moves neither).
- `1195-first-item-around-floats` — `probeOffset()`, which is `0` for an
  `inline-block` and the half-leading for an `inline`.
- `1196-a-float-inside-an-inline-box-is-not-laid-out` — the same offset in its
  `add()` helper.

Checked the way Phase 1212 checked it: with `inline_content_height` answering
Liberation Mono's metrics (1705 and 615 of 2048) for a family naming `mono` —
an 18px content area in a 20px line — `make test` ran **all 1,108 suites
passed**; the same simulated face failed `1156`, `1175`, `1195` and `1196`
before they were mended, which is what says they measure the face now.

## Verified

- The probe, both engines, one block per page so the line starts at `y=0`
  (`font: 16px monospace`, `line-height` 8, 12, 20, 30, 44):
  `dy = -4, 0, 5, 12` in the engine and **the same four numbers** in Chromium
  158 through `tools/watch/chrome.sh`; the 8px case is the one below.
- `make test` → all 1,108 engine suites passed, the new
  `an_inline_boxs_content_area_stands_in_its_half_leading` among them.
- The new suite fails on `main`: with the two lines reverted, its 30px case
  asserts `offset == half_leading(30)` and the offset is `0` where the
  half-leading is `5`.
- What did not change: the content area's height (1212's), the painted band
  (row 135), the line's height, the blocks below, and a float's or an
  inline-block's place, which the rule does not move.

## Still open

- **A line box shorter than its strut.** `line-height: 8px` at `font: 16px`
  gives a 9.54px line here where Chromium gives 8, because `finish_line` takes
  the line's height from the strut's ascent and descent rather than from its
  `line-height`; the span in that line therefore stands at `-5` where the
  browser has `-6`. It is the line box's arithmetic (`finish_line`), not the
  rectangle's; it wants a row of the table, which `AGENTS.md` cannot take until
  it is under the 80,000 bytes it may weigh, so it is recorded here and in the
  row's file until then.
- **A line of two font sizes**, the row's other residue: each box is centred in
  the line box here where Chromium aligns them on the baseline, so a 10px span
  beside a 16px one is 1px off in both directions where it was 6px off in one.
  Measured, named, and left: it is the baseline's arithmetic.

## Files

`src/layout/LayoutTree.cpp` (the fragment pass),
`tests/suites/1253-an-inline-boxs-content-area-stands-in-its-half-leading.cpp`,
`tests/suites/1156-an-absolutely-positioned-box-has-no-float.cpp`,
`tests/suites/1175-a-relative-floated-or-inline-box-is-moved-by-its-insets.cpp`,
`tests/suites/1195-first-item-around-floats.cpp`,
`tests/suites/1196-a-float-inside-an-inline-box-is-not-laid-out.cpp`,
`docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md`

## Gates

```text
make test              all 1,109 engine suites passed; cross-origin suite 114 checks, 0 failures
make suite (this one)  passed
make -j2 asan-suite    passed (ASan + UBSan), this suite alone
make js-conformance    1,154/1,158, 0 crashes, 0 timeouts
```
