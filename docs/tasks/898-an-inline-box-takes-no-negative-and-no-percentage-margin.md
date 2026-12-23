# An inline box takes no negative margin and no percentage margin, and its rectangle leaves its padding out

A `<span>` with `margin-left: 20px` starts 20px further on, and that is the
one horizontal margin an inline box takes. Measured on 7 December 2026 by the
landing session, `main` at `79f3e55`, in a block 400px wide:

| on the `<span>` | here | by the standard |
| :--- | :--- | :--- |
| `margin-left: 20px`, first on its line, for comparison | at 20 | 20 |
| `margin-left: -20px`, first on its line | at 0 | -20 |
| `margin-left: 5%` | at 0 | 20 |
| `margin-left: -8px` after two letters | right after the letters | 8 back |
| `margin-left: 5%` after two letters | right after the letters | 20 further |
| `padding-left: 20px`: `getBoundingClientRect().width` | the letter alone, 9.63 | 29.63 |
| the same, painted | a rectangle 20 wide and then the letter: right | |
| `padding-left: 5%`, painted and read | no padding | 20 |

So a negative margin, which is how a label is pulled over an icon, does
nothing; a percentage in a margin or a padding is dropped; and a padded
inline box is painted with its padding and measured without it, so a script
that asks where the box is gets the text's rectangle.

**Done in Phase 991** ([phase](docs/phases/991-an-inline-box-margin-padding-and-its-rectangle.md),
[finding](docs/findings/991-an-inline-boxes-percentages-were-never-resolved.md)): every
row of the table but the two for comparison, and the two comparison rows still hold.
A negative margin is a margin and pulls the pen back; a percentage margin and padding
are shares of the containing block (5% of 400px is 20) both in the line and in the
paint; and the rectangle a script reads is the **border box**, so a padded box is
9.6328125 of glyphs plus its 20px of padding, and one whose padding is painted reads
the spacer once and not twice. The probe above now prints
`a -20 9.63 | b 20 9.63 | c 0 29.63`.

**Still open:** the split-inline pass (`<a>` holding a `<div>`) and a box broken
across two lines each union a rect of their own, neither measured against a padding
yet; a percentage **height** on an inline box still has no containing block to be a
share of.

How it was seen:

```
printf '<!doctype html><body style="margin:0;font:16px/20px monospace"><div style="width:400px"><span id=a style="margin-left:-20px">x</span><br><span id=b style="margin-left:5%%">x</span><br><span id=c style="padding-left:20px">x</span></div>' > /tmp/inl.html
printf 'for (const id of ["a","b","c"]) { const r = document.getElementById(id).getBoundingClientRect(); console.log(id, r.left, r.width); }' > /tmp/inl.js
build/litebird --run-script /tmp/inl.js /tmp/inl.html     # a 0 9.63 | b 0 9.63 | c 20 9.63, where a -20 9.63 | b 20 9.63 | c 0 29.63
```

## Files

The inline layout (`src/layout/`, where an inline box's margin is added to
the line's pen), `src/layout/LayoutBox.cpp` (`resolve_percentages`, which an
inline box does not reach), the code behind `getBoundingClientRect` for an
inline box, a suite of its own.

## Described in

CSS 2.1 §8.3 (margins apply to inline boxes horizontally), §8.4 (padding),
§10.3.1; CSSOM View §6 (`getBoundingClientRect` is the union of the border
boxes); the trial of #892 in the watch of 7 December (#898).
