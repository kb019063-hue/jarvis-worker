# Atomic inline placement across wrapped bidi lines still differs from Chromium

**Phase 1461** ([phase](../phases/1461-atomic-inline-soft-wrap-context.md),
[finding](../findings/1461-soft-wraps-closed-css-isolates.md)) collects each
multi-line segment with bidi or atomic-inline context as one continuous inline
stream instead of synthesizing fresh CSS isolate controls at every physical
line. Atomic-inline markers now
use the shared UAX #9 levels across soft wraps, while `<br>` and preserved
newlines still close those controls. The focused regression and the standard
reference gate pass, and the diagnostic atomic-marker matrices agree with
Chromium.

**Still open:** the exact historical `/tmp/atomic-wrap` `ascii-pre` and
`text-fffc-no-space` files are no longer available, so those two original
probes could not be rerun. Recreated versions agree. General
`white-space: pre-wrap` preserved-space wrapping, general RTL overflow
alignment, text-only literal U+FFFC line breaking, and the separate
`ltr-bdo`/`rtl-iso` issues remain outside this scoped fix.

## Files

`src/layout/LayoutBox.cpp`, `tests/suites/1461-atomic-inline-soft-wrap.cpp`,
`docs/phases/1461-atomic-inline-soft-wrap-context.md`, and
`docs/findings/1461-soft-wraps-closed-css-isolates.md`.

## Described in

[Phase 1461](../phases/1461-atomic-inline-soft-wrap-context.md) and
[finding 1461](../findings/1461-soft-wraps-closed-css-isolates.md).

## Note

The fixed-size marker probes use element rectangles rather than Range/caret
geometry. The continuous collection is used only for multi-line soft-wrap
segments with bidi or atomic-inline context; single-line segments and ordinary
LTR segments retain their previous path, with the old collection as a fallback
if source mapping validation fails.
