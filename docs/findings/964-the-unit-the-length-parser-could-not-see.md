# Finding 964 — the unit the length parser could not see, and the stretch that stopped one level short

Two defects, both of them a value that reached layout without its unit or
without its second reader.

## The percentage a length parser answers as a number

`StyleResolver::parse_length()` is a length parser, and its last line says so:
"Percentages need a containing block, which a length parser does not have; they
are resolved by the layout stage instead" — and then it returns the bare
number. Every caller that has a containing block at layout time keeps the
share in a separate field (`width_percent`, `height_percent`, `margin_percent`,
`padding_percent`, `text_indent_percent`), and every caller that does not, or
that was written before someone cared, stores the bare number.

`gap` was in the second group. `gap: 5%` became `5.0f` in three fields, and the
flex code's `s.grid_column_gap > 0.0f ? … : s.gap` cannot tell it from
`gap: 5px`. The engine spaced by five where Chromium spaces by twenty.

What makes this worth a finding rather than a fix: **the value is not wrong, it
is untyped.** The parser is honest, the cascade is honest, and the layout is
wrong, because a `float` carries no unit. `margin: 5%` was right for the same
reason `gap: 5%` was wrong — someone added `margin_percent` when they needed
it. The defect is not in any function; it is in the list of fields somebody
thought of.

The test that catches this class is a question and not a number: *for every
property whose percentage a containing block resolves, is there a field beside
the pixels, and does the layout read it?* `getComputedStyle` cannot answer it —
it read `5%` correctly all along, because it never took the pixel path.

## The stretch that stopped one level short

`align-items: stretch` sets a flex item's content height to the line's cross
size, after the item has been laid out. For a leaf that is the whole story. For
a flex container it is half of one: the container laid **its own** items out
during the pass that came before, against a height it did not yet have. An item
that asked for no height stayed at zero, and nothing came back for it.

The engine now carries the stretched size into a second run of the inner flex
layout. Two things had to be true for that to work, and each was found by a
wrong number rather than by reading:

- **The size is the content box, not the margin box.** `line_cross` is a margin
  box, so the content height is what the margins, border and padding leave — the
  same subtraction the leaf case already did.
- **`-(size + 1)`, not `-(size)`.** The box has one basis slot and `-1` already
  means "none". Storing the size as its own negative makes a stretch to zero
  indistinguishable from no stretch, and the box comes out one pixel tall
  instead of zero — which is exactly what the first version did.

The second is the kind of error a sentinel invites: `-1` was already taken, and
the value it was reused for has a zero. `-(size + 1)` costs one subtraction and
a comment.

## What would have caught both

One page asked two ways: the layout's own `getBoundingClientRect` beside the
computed style that claims to be the same answer. The engine had both numbers
and no question joining them — the pattern of finding 873, seen from the other
side. Suite 964 is that page for two properties; the general form is still
open.
