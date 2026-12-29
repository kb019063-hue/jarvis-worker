# Finding 1461 — soft wraps closed CSS isolates too early

`apply_bidi_to_line_impl` synthesizes the controls for CSS `unicode-bidi`
isolates, embeddings, and overrides. Phase 1446 called that collector once per
physical line before resolving a shared paragraph. Consequently, a line ending
in the middle of an inline isolate received a synthetic PDI, and the next line
received a new RLI/LRI. The resulting paragraph was not the logical inline
stream that Chromium resolves.

This is especially visible at an atomic inline. Its U+FFFC is neutral, so its
level depends on the strong text on both sides of a soft wrap. In the recreated
`isolate-no-space` fixture, Litebird put the marker before `ab`; Chromium put
it after `ab`, at the RTL paragraph's right edge. The two engines made the same
two line boxes, so this was a run-resolution/placement error rather than a
line-breaking difference.

The fix is to collect a whole forced-break segment without line-boundary
control synthesis, resolve that stream once, and map each physical line back to
its own source fragments and paragraph range. The existing L2 run splitter and
atomic-inline placement then operate on the shared levels. Forced breaks are
partitioned before collection, so they still close and reopen the CSS controls.

The continuous mapping is validated before it replaces the old context. This
keeps the change limited to multi-line soft-wrap segments and preserves the
previous behavior as a fallback for an unsupported mapping.

## Verification

The focused 1461 regression, the historical 1446 suite, the standard
`make reference-diff` gate, the full engine test target, and the two diagnostic
atomic-marker matrices recorded in [Phase 1461](../phases/1461-atomic-inline-soft-wrap-context.md)
passed as described there. The patched engine fixed ten atomic-marker
differences in the 128-page matrix and had no new differences; the 258-page
matrix had zero disagreements.

General preserved-space wrapping and text-only literal U+FFFC line breaking
remain separate findings. The exact historical `/tmp/atomic-wrap` files were
not available for a before/after rerun.
