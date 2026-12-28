# 1019. Measured text was a writable bag

An HTML/offscreen context's `measureText()` returned twelve writable own
properties on an ordinary object. `TextMetrics` was not exposed at all, so a
library could neither identify the result by its interface nor borrow a
readonly branded metric getter.

Phase 1019 adds the nonconstructible, realm-local TextMetrics interface and
readonly snapshot attributes in the DOM bindings, including worker globals
and `self`. It preserves every existing numeric measurement and owns no
canvas/context reference. The two existing em-height results are retained:
they are in HTML's IDL though this Chromium does not expose them.

The native red/green and independent Chromium/main/candidate trial are in the
[phase](../phases/1019-a-measured-text-has-the-textmetrics-interface.md).
Source-pinned trial on `fd8b7f80`: 224 script answers and 144 real PNG samples
mended, zero LOST; 360 numeric answers unchanged, with pre-existing browser
differences named. Canonical own ASan/UBSan, 942 native suites plus 114
cross-origin checks, twelve broad gates, strict 119-page pixel comparisons
and all seven exclusive fuzz lanes passed. Read-heavy getter access is
37.60% slower; batched creation plus reads is 13.28% faster, with identical
peak-RSS medians. The phase records both costs, not a blanket speedup.
The wider canvas-interface task is deliberately left open.
