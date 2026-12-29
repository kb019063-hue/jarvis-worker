# Finding 1446 — wrapped lines lost their bidi paragraph context

`apply_bidi_to_line_impl` resolved a fresh UAX #9 paragraph for every physical
line. That is sufficient for a single line, but neutral characters, numbers,
and embedding levels can depend on strong text on another soft-wrapped line.
The old path therefore painted some RTL wrapped lines and isolate/override
runs in a different order from Chromium.

A forced break is a different case. CSS Writing Modes treats `<br>` and a
preserved newline as a bidi paragraph boundary, and closes and reopens the
CSS-injected controls around that boundary. Concatenating every physical line
into one context fixes soft wraps but breaks the explicit-`<br>` cases; the
two cases must be partitioned, not treated alike.

There was also a UA-default mismatch: Litebird gave `<bdo>` the legacy
`unicode-bidi: bidi-override`, while Chromium and the HTML Standard give it
`isolate-override`. The isolation part changes how surrounding neutral text
resolves around the override.

The fix is in Phase 1446. General `white-space: pre-wrap` preserved-space
wrapping is a separate issue and is not changed here. Atomic inline placement
also remains open in the `ascii-pre` and `text-fffc-no-space` probes; see
[the follow-up task](../tasks/1446-atomic-inline-placement-across-wrapped-bidi-lines.md).
