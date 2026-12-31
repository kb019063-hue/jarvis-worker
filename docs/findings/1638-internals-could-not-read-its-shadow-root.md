# Finding 1638: internals could not read its shadow root

ElementInternals attachment and string defaults exist since Phase 1605, but
`ElementInternals.prototype.shadowRoot` is missing. Even an eligible autonomous
custom element cannot use that accessor to reach its own closed root. The
root also lacks DOM's available-to-internals state, which must remember
whether the host was custom/precustomized when it attached the root.

Phase 1638 implements the getter and creation-time gate. The expanded
66-snapshot independent Chromium oracle matches completely (55 mended,
0 lost), agrees 66/66 with jsdom, and native availability/lifetime checks pass.

Full verification is blocked: the ordinary complete unit run twice hits a
worker-startup assertion, and a clean base control reproduces the same failure;
both versions pass that worker suite alone. Fresh focused feature/1605 suites,
66/66 Chromium agreement, and the eight conformance/differential targets now
pass their existing gates; this does not replace the original whole-process
check. No root cause or completed ordinary current-head full pass is claimed.
The PR remains draft/WIP, with a separate worker task and the exact
measurements recorded in [the phase](../phases/1638-element-internals-shadow-root.md).

The approved own-sanitizer wrapper was stopped near the sandbox memory limit
while compiling the combined unit translation unit, before the feature suite
ran; [that separate build blocker](../tasks/1638-own-sanitizer-suite-build-exhausts-sandbox-headroom.md)
keeps sanitizer-unit verification pending. The separately permitted seven-part
sanitizer fuzz recipe completed with zero findings, but is not a replacement
for the unexecuted feature suite. No manual unit workaround is used.

Declarative roots and the other Internals/accessibility APIs remain open.
