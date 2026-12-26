# Atomic inline placement across wrapped bidi lines still differs from Chromium

**Still open:** Phase 1446 makes soft-wrapped lines share their bidi paragraph
context and keeps explicit `<br>` boundaries separate. It does not establish a
general fix for atomic inline placement. In the differential probes, the
`ascii-pre` and `text-fffc-no-space` cases in `/tmp/atomic-wrap` still disagree
with Chromium 158.0.8127.0. Those cases need a separate atomic-inline layout
investigation; this phase does not claim that every inline marker is placed
correctly.

General `white-space: pre-wrap` preserved-space wrapping is a separate issue.
Phase 1446 deliberately does not change it, and the `ltr-bdo` and `rtl-iso`
marker probes remain outside this scoped fix.

## Files

`src/layout/LayoutBox.cpp`, `src/text/Bidi.cpp`, and
`tests/suites/1446-wrapped-bidi-paragraph-context.cpp`.

## Described in

[Phase 1446](../phases/1446-wrapped-bidi-paragraph-context.md) and
[finding 1446](../findings/1446-wrapped-lines-lost-their-bidi-paragraph-context.md).

## Note

Found while comparing Litebird with Chromium during the wrapped-bidi work.
The fixed-size marker probes use element rectangles rather than Range/caret
geometry, so they do not make the remaining atomic-inline differences disappear.
