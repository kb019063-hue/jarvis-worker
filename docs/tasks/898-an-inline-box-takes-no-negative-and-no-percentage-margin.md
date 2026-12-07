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

**Still open:** every row but the first and the seventh.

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
