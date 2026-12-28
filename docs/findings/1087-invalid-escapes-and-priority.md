# Escaped names must be validated before decoding

**Finding 1087.** Phase 993 preserved backslashes before line breaks rather
than deleting them. Name and image declaration paths then accepted some of
those invalid values, exposing their raw text in computed style. Its custom
property parser also retained a priority identifier whose letters used escapes.

Phase 1087 rejects the invalid escape in the four grammars of the reported
regression and rejects the invalid background-image `none` with a trailing
backslash; valid strings and deferred variables are not rejected by that
check. It recognizes escaped `important` only at a top-level literal bang in
custom property declarations. Attribute, CSSOM and stylesheet paths share the
checks. On Lander's original page, Chromium 158 and baseline `96dec67` grade
9,650 answers: 69 mended, none lost. A broader seven-door page grades 10,193:
612 mended, none lost. See the phase for reproducible commands and scope.

This is a bounded correction, not validation of all CSS values. Ordinary
property escaped-priority support and other pre-existing browser differences
are not claimed as fixed.

Phase: `docs/phases/1087-invalid-escapes-and-priority.md`.
Task: `docs/tasks/1023-a-backslash-before-a-line-break-shows-in-the-computed-value.md`.
