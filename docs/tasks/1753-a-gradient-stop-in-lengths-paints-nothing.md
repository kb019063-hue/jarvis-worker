# A gradient stop in lengths paints nothing, and a two-position stop drops its layer — **claimed by no one**

**Still open:** `parse_gradient_stop` (`src/css/StyleResolver.cpp`, the function
beginning at the comment "Split stop into color token (may contain
parenthesized args) and optional percentage") reads a stop's position only when
the token ends in `%`:

    if (toks.size() == 2) {
        std::string_view pos_tok = toks[1];
        if (pos_tok.empty() || pos_tok.back() != '%') return false;

and `parse_linear_gradient` answers `false` for the whole declaration when any
one stop fails, so the layer is dropped and nothing is painted at all. CSS
Images 3 §3.5 gives a stop three forms of position — `<percentage>`,
`<length>`, or both listed twice for the multi-position form of CSS Images 4
§3.5.2 — and two of the three therefore paint no pixel.

Measured on 27 December 2026 on `main` (`940193124`), 80 by 16 hosts in an
800x600 page, a whole-row read of the flat colour at x = 2, 20, 39, 60, 79:

| `background` | Chromium 158 | this engine |
| :--- | :--- | :--- |
| `linear-gradient(to right, red 0%, blue 40%)` | ramp, blue from x40 | ramp, blue from x40 |
| `repeating-linear-gradient(to right, red 0%, blue 25%)` | 4 stripes | 4 stripes (`rgb(223,0,32)`, `rgb(96,0,159)`, …) |
| `linear-gradient(to right, red 0px, blue 40%)` | ramp | **white, every pixel** |
| `linear-gradient(to right, red 0, blue 40%)` | ramp | **white, every pixel** |
| `linear-gradient(to right, red 20%, blue 0px)` | ramp | **white, every pixel** |
| `linear-gradient(to right, red 0 40px, blue 40px 80px)` | two flat halves | **white, every pixel** |
| `repeating-linear-gradient(to right, red 0 10px, blue 10px 20px)` | 4 stripes of 20px | **white, every pixel** |

Two separate faults, both in that one function:

- **A position that is not a percentage** — `0`, `40px`, `1em`, and the
  `<length-percentage>` a two-position stop's second number may be — returns
  `false`, and the returning `false` is the layer's death, not the stop's.
- **A two-position stop** (`red 0 40px`, one colour with two positions) is
  rejected before that, by `toks.size() > 2`, though the tokenizer has already
  split the colour from both numbers correctly.

The fix is one function's grammar plus the type it writes into
(`GradientStop::position` is a `float` fraction with a `-1` "unset" sentinel; a
length needs its own slot and the painter must resolve it against the gradient
line's length, which it already computes for percentages). It is **not taken
yet**: on 27 December 2026 five open pull requests name
`src/css/StyleResolver.cpp` among their files (#1751, #1748, #1741, #1729,
#1674, #1556), so a change there now would conflict with one of them.

## Files

`src/css/StyleResolver.cpp` — `parse_gradient_stop`, and the three parsers
that call it (`parse_linear_gradient`, `parse_radial_gradient`,
`parse_conic_gradient`); `include/litebird/css/StyleResolver.hpp` —
`GradientStop`.

## Described in

CSS Images 3 §3.5 (colour stop positions: `<percentage>`, `<length>`, or
`<length-percentage>`), §3.4.3 (the fixup, which this engine runs on fractions
only), §3.4.4 (repeating, which relies on the fixup); CSS Images 4 §3.5.2 (a
stop with two positions).

## Note

Found while checking the family remainder recorded in
[task 1106](1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md)
— "`repeating-linear-gradient` rasterizes no gradient pixels anywhere, on plain
blocks too" — which is not what `main` does: a repeating gradient of percentage
stops paints its stripes (the second row of the table), on an inline box and on
a plain block alike. What fails is the length form, repeating or not.
