# Finding 1638: internals could not read its shadow root

ElementInternals attachment and string defaults exist since Phase 1605, but
`ElementInternals.prototype.shadowRoot` is missing. Even an eligible autonomous
custom element cannot use that accessor to reach its own closed root. The
root also lacks DOM's available-to-internals state, which must remember
whether the host was custom/precustomized when it attached the root.

Phase 1638 is in progress, with a 64-snapshot independent Chromium oracle.
Implementation and completed verification will be recorded in
[the phase](../phases/1638-element-internals-shadow-root.md).

Declarative roots and the other Internals/accessibility APIs remain open.
