# Finding 1638: internals could not read its shadow root

ElementInternals attachment and string defaults exist since Phase 1605, but
`ElementInternals.prototype.shadowRoot` is missing. Even an eligible autonomous
custom element cannot use that accessor to reach its own closed root. The
root also lacks DOM's available-to-internals state, which must remember
whether the host was custom/precustomized when it attached the root.

Phase 1638 implements the getter and creation-time gate. The expanded
66-snapshot independent Chromium oracle matches completely (55 mended,
0 lost), agrees 66/66 with jsdom, and native availability/lifetime checks pass.

Historical local whole-process verification was blocked: the ordinary complete unit run twice hits a
worker-startup assertion, and a clean base control reproduces the same failure;
both versions pass that worker suite alone. Fresh focused feature/1605 suites,
66/66 Chromium agreement, and the eight conformance/differential targets now
pass their existing gates; this does not replace the original whole-process
check. No root cause or completed ordinary current-head full pass is claimed.
A separate worker task preserves the exact
measurements recorded in [the phase](../phases/1638-element-internals-shadow-root.md).

The approved own-sanitizer wrapper was stopped near the sandbox memory limit
while compiling the combined unit translation unit, before the feature suite
ran; [that separate build blocker](../tasks/1638-own-sanitizer-suite-build-exhausts-sandbox-headroom.md)
keeps local sanitizer-unit verification pending. The separately permitted seven-part
sanitizer fuzz recipe completed with zero findings, but is not a replacement
for the unexecuted feature suite. No manual unit workaround is used.

Declarative roots and the other Internals/accessibility APIs remain open.

After the person requested reconciliation, merged current main `2ad04f9a0`
cleanly. Fresh native 1638/1605 checks, Chromium 66/66, and all eight normal
conformance/differential targets pass unchanged gates. The actual three-way
browser trial against a freshly built unmodified current-main binary reports
55 mended, LOST 0 out of 66 lines. Detailed commands/hashes/counts are in the
phase. A full workflow dispatch was refused by GitHub permissions (HTTP 403),
not by a test. Normal push-triggered CI must pass before ready handoff;
full sanitizer/deep checks remain mandatory on the landing lot before merge.
Readiness for that pipeline does not turn the interrupted local own-suite
compile, old allocator control, or pre-reconciliation fuzz into a sanitizer
unit pass. The two infrastructure tasks remain open.

The first reconciled-head short CI (52996620070) passed ten jobs but failed
the late Phase 906 container-rule timing assertion (251.169 ms / 200 ms).
The identical suite passes alone on both clean main and this branch; cause
remains open in [a separate timing task](../tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md).
It is distinct from the historical Worker stall. The PR remains draft/WIP
pending final-head whole-process CI success; no timing budget or CI policy
is changed and no causal conclusion is inferred from those isolated passes.
