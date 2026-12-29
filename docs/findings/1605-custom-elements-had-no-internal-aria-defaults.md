# Finding 1605: custom elements had no internal ARIA defaults

`HTMLElement.prototype.attachInternals` and the `ElementInternals` global
are absent on the baseline. A custom element cannot keep `role` or nullable
ARIA string defaults separate from author content attributes through the
standard interface. Its constructor must currently mutate the host to express
those strings, which has different mutation/reaction and override semantics.

Phase 1605 is in progress: attachment foundation and the 44 raw-string
members only. The independent Chromium oracle and eventual verification are
recorded in [the phase](../phases/1605-element-internals-aria-string-defaults.md).
Forms, states, reference-valued defaults and computed accessibility are not
part of this finding's fix.
