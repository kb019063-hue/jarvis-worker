# Finding 611 — the decoration longhands were dropped, and so was one of them

Status: **resolved** for style, colour and thickness, and for the line longhand.
Phase 611, `docs/phases/611-text-decoration-style-colour-thickness.md`.

## The finding

`text-decoration-style`, `-color` and `-thickness` were in the list of supported
properties (except thickness, which was missing from it) and had no branch in
the cascade. The parser accepted them, and the cascade read them and did
nothing. Nothing in `ComputedStyle` could hold them, so a painter could not have
used them.

`text-decoration-line` had the same fault and no list entry excused it: it was
in the list, and the cascade had no branch for it. The shorthand, which was the
only route that worked, read its first words and ignored the rest, so
`text-decoration: underline wavy red` looked right to a reader and was a solid
underline in the default colour.

## Why nothing noticed

The shorthand's lenient parser is the reason. `text-decoration: underline
wavy red` produces an underline, which is the one thing a test of "is the
underline drawn?" checks. The three longhands produced no visible difference
from their initial values, so the only test that could have failed was one that
asked for the style, not the ink. `getComputedStyle` reported the declared
strings, which is why the wrong answer read as right in the DOM tests too.

## The rule it breaks

CSS Text Decoration 3 §2.1: the shorthand sets every longhand it names and
resets the rest, and a value with a part the grammar does not allow is invalid
as a whole. The parser here did neither. The fix is the same for each of the
three: a field in `ComputedStyle` that paint can read, a branch in the cascade
that sets it, and a decision at paint time where the value depends on
something the cascade has not yet settled (`currentcolor`, a percentage of the
font size).

## What is still open

The position longhands (`text-decoration-underline-position`, `-offset`) are
not implemented, and `inherit` is not taken from the parent for the decoration
longhands; see the phase document, section 5.
