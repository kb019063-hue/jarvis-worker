# Finding 1605: custom elements had no internal ARIA defaults

`HTMLElement.prototype.attachInternals` and the `ElementInternals` global
are absent on the baseline. A custom element cannot keep `role` or nullable
ARIA string defaults separate from author content attributes through the
standard interface. Its constructor must currently mutate the host to express
those strings, which has different mutation/reaction and override semantics.

Phase 1605 adds eligible autonomous custom-element attachment and the 44
raw-string defaults as a branded GC-traced object with independent storage.
Definition-time disabled-feature conversion and the upgrade construction
window gate attachment; failures do not consume an attachment or install a
partial definition. Default writes change no host attribute, mutation record
or attribute callback.

Independent Chromium verification: 545 snapshots, 540 mended, 0 lost. The
native suite additionally proves target retention and collection of the
host/internals cycle. All 1,372 plain suites, required corpora/differentials,
the focused ASan/UBSan suite and exclusive seven-lane fuzz pass. Source pins,
commands, jsdom disagreements and added-work costs are recorded in
[the phase](../phases/1605-element-internals-aria-string-defaults.md).
Forms, states, shadow-root access, reference-valued defaults and computed
accessibility are not part of this finding's fix.
