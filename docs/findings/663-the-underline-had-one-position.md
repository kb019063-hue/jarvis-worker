# Finding 663 — the underline had one position, whatever the author wrote

Status: **resolved** for position and offset. Phase 663,
`docs/phases/663-text-underline-position-offset.md`.

## The finding

`text-underline-position` and `text-underline-offset` were not in the parser's
list of supported properties. Every declaration of them was dropped at parse
time, so the cascade and the painter never saw them. The underline was always
half a descent below the baseline.

## Why nothing noticed

Both properties default to the position the painter already used, so a page that
did not set them looked right, and the one that did set them looked the same.
The Phase 611 and 633 suites checked painted rectangles of the line's own
declarations and never set a second decoration property.

## The rule it breaks

CSS Text Decoration 4 §3.1 and §3.3: both properties are inherited, neither is
reset by the `text-decoration` shorthand, and the offset moves the underline from
the position that `text-underline-position` names.

## The fix

Parsed, stored with the decoration state, inherited, and read by the painter
(Phase 663, section 2). The parser also refuses a bare non-zero number for the
offset, because the length parser would otherwise read it as pixels.
