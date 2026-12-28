# Phase 517 — dialog Escape dismissal and native-control rendering research

## What was wrong

The frozen MDN holdout H3 exposed gaps in modal-dialog dismissal and presentation:
Escape did not complete the browser's cancel-request lifecycle, and the dialog's
closed/open rendering, backdrop, focus restoration, `returnValue`, and outside
inertness did not match the expected interaction. The same holdout also exposed
pixel differences in native buttons and selects. Interaction success is not
visual parity: strict full-RGBA pixel equality remains the acceptance target.

## What changed

The dialog Escape path now dispatches a trusted `keydown`, respects cancellation
of that event, then dispatches a cancelable, non-bubbling `cancel` event. If not
canceled, the implementation performs the dialog close steps directly rather
than invoking an author-overridable `close` method. The existing dialog work
also covers modal/backdrop state, `returnValue`, focus restoration, and inert
outside controls. Native button/select metrics and painting were adjusted, and
the select's intrinsic border-box width is asserted by the H3 suite.

The pixel investigation was extended to Chromium 131's source. Blink's user
agent stylesheet specifies control defaults and layout, while the default
platform theme paints the button border/fill and select chevron. The exact
paint operations and why CSS/glyph approximations plateaued are recorded in
`docs/findings/517-chromium-native-control-pixels.md`.

## Verified

- `make test`: **554 engine suites** and **114 cross-origin checks** passed on
the PR head (as reported in PR validation).
- Frozen H3 holdout at 800×600: interaction gate passes; differing pixels are
  **730 before, 2,987 with the dialog open, and 730 after**.
- The H3 regression suite asserts a **122px** native-select border-box width.
- PR #517 CI on head `2dd6a2d4e42d51384741b2322bb28b4b5af7da59`: all
  non-skipped checks passed; deep/oversized and sanitizer jobs were skipped.
- Chromium 131 source review: `html.css`, `web_theme_engine_default.cc`, and
  `native_theme_base.cc` at tag `131.0.6778.0`.

## Still open

Strict full-RGBA equality is **not** achieved. H3's open-state error is 2,987
pixels, compared with 730 before and after. The button/select native-theme
rasterization remains an identified source of the difference; ordinary CSS
borders and text-glyph approximations do not reproduce those native paint
operations. H1/H4 retain their known unrelated failures. Deep/oversized and
sanitizer CI suites were skipped on this head.
