# Finding 517 — native-control pixels are painted by Chromium's platform theme

**Severity:** open — visual conformance; strict pixel-equality target not met.

## What was wrong

The H3 dialog holdout includes native buttons and a select. Matching their
computed CSS values and approximating their chrome with ordinary CSS borders or
text glyphs did not reproduce Chromium's rasterized output. This matters even
after the modal interaction itself passes: the H3 open-state image still differs
by 2,987 pixels at 800×600.

## What the source shows

Research against Chromium tag `131.0.6778.0`:

- Blink's `third_party/blink/renderer/core/html/resources/html.css` defines
  control defaults and layout. For buttons it uses a 2px outset `ButtonBorder`,
  `ButtonFace`/`ButtonText`, 1px vertical and 6px horizontal padding, and
  `border-box`. Selects use a 1px border, zero radius, and `border-box`.
- `third_party/blink/renderer/platform/theme/web_theme_engine_default.cc`
  maps Blink button and menu-list parts to native-theme paint parameters.
- `ui/native_theme/native_theme_base.cc` paints a button with an antialiased,
  rounded 1px border/fill, and paints the select chevron as an antialiased
  stroked path.

Therefore the UA stylesheet explains the control's layout and defaults, but not
all of its pixels. The border/fill and arrow are drawn by dedicated theme paint
routines. A CSS box border and a font glyph are not equivalent renderings of
those operations.

## Attempt and measurement

A temporary rounded native-button stroke approximation was tested and reverted:
H3 changed from **730 / 2,987 / 730** (before / open / after) to **747 / 3,103 /
747**, a regression. Do not reapply that approximation. Explicit DejaVu Sans
selection changed zero pixels; Tinos substitution and fractional-area border
antialiasing also regressed the open-state error (8,961 and 3,368 respectively)
and were discarded. Matching the select to a 122px border-box width and its
adjacent label gap did improve the result, but did not reach equality.

## Verification

- Source reviewed at the three Chromium 131 URLs listed above.
- Frozen H3 holdout at 800×600: interaction gate passes; latest measured AE is
  **730 before / 2,987 open / 730 after**.
- `make test`: **554 engine suites + 114 cross-origin checks** passed (PR #517
  validation).

## Still open

Strict full-RGBA equality remains unmet. The exact remaining contribution of
native-theme controls has not been isolated from other pixels in the open-state
image. Closing the gap likely requires a pixel-grounded implementation of the
relevant theme paint behavior, followed by repeated holdout comparison; no
parity claim is made here.
