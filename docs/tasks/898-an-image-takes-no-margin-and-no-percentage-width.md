# An image takes no margin, and a percentage in its width is dropped

An `<img>` is laid out with the width and the height it is given in pixels and
nothing else of its box: no margin on any side, no percentage, no `max-width`.
Measured on 7 December 2026 by the landing session, `main` at `79f3e55`, in a
block 400px wide, with a 96px black PNG rendered by `--render-png` and the
same boxes read by `getBoundingClientRect`:

| on the `<img>` | here | by the standard |
| :--- | :--- | :--- |
| `margin-left: 20px; width: 20px` | drawn from x 0 | from 20 |
| the same after two letters | right after the letters | 20 further |
| `margin-left: -10px` | from 0 | from -10 |
| `margin-left: 5%` | from 0 | from 20 |
| `display: block; margin-left: 20px` | from 0 | from 20 |
| `width: 50%` | nothing drawn, 0 wide | 200 wide |
| `display: block; width: 50%` | 0 wide | 200 |
| `width: calc(100px + 25%)` | 100 | 200 |
| the attribute `width="50%"` | 50 | 200 |
| `width: 300px; max-width: 50%` | 300 | 200 |
| `width: 300px; max-width: 100px` | 300 | 100 |
| `width: 20px; min-width: 100px` | 20 | 100 |
| `margin-top: 20px`, inline and `display: block` | at the top of its line | 20 lower |
| `margin-right: 20px`: the next image | right after it | 20 further |
| `display: block; margin-bottom: 20px`: its block's height | 20 | 40 |
| `padding-left: 20px`, `border-left: 20px solid`, for comparison | 40 wide | 40 |
| `width: 200px`, for comparison | 200 | 200 |

`img { max-width: 100% }` is the line nearly every page has, and
`width: 50%` on a picture is how two stand side by side. An `inline-block`
with the same declarations is right in every row.

**Done in Phase 1006** ([phase](docs/phases/1006-an-image-takes-a-margin-a-share-and-its-intrinsic-size.md),
[finding](docs/findings/1006-a-replaced-element-was-sized-once-and-never-again.md)): every row
of the table, and the two comparison rows still hold. A margin on an image is
in the line (a negative one pulls the pen back, a percentage is a share of the
400px block); `width: 50%` and `width="50%"` are 200; `width: calc(100px + 25%)`
is 200; `min-width` and `max-width` clamp the size, in the box-sizing the
declaration asked for; and an image nobody sized takes its **intrinsic** size,
which this branch had made unreachable — `0.0f` was written under the branch
that looks like it handles that case. The probe above now prints
`a 20 20 | b 0 200`.

**Since (23 December 2026):** the one-dimension ratio clause holds —
`width: 200px` on a 96x96 image is 200x200 here as in Chromium 158
(Phase 1279 gave the replaced box its effective ratio; the `200x96`
above predates it), and the percentage-height half of this row's family
landed in [Phase 1375](../phases/1375-a-percentage-height-survives-the-block-in-inline-split.md)
([finding](../findings/1375-the-split-box-swallowed-the-share.md)): a
`height: 50%` on a picture or an `inline-block` is the containing
block's share even where a block sibling's arrival split the line, and
an atomic inline receives the containing height at all.

**Since (24 December 2026):** the row's last line closed with
[Phase 1418](../phases/1418-object-fit-and-object-position-paint.md)
([finding](../findings/1418-the-cascade-read-the-fit-and-the-painter-ignored-it.md)):
`object-fit` and `object-position` paint — the fit sizes the picture
inside its content box (`contain` letterboxes, `cover` crops through a
clip, `none` draws the intrinsic size, `scale-down` takes whichever of
the two scales down less) and the position moves it through the free
space the way a background's first tile is placed, on inline pictures
and block ones alike.

**Still open:** — the row's clauses are all closed (sizing in Phase
1006, percentage heights in Phase 1375, the one-dimension ratio in
Phase 1279, paint here).

How it was seen:

```
printf '<!doctype html><body style="margin:0"><div style="width:400px"><img id=a src="%s/tests/wpt-reftests/css-backgrounds/support/black96x96.png" style="margin-left:20px;width:20px;height:20px"><br><img id=b src="%s/tests/wpt-reftests/css-backgrounds/support/black96x96.png" style="width:50%%;height:20px"></div>' "$PWD" "$PWD" > /tmp/img.html
printf 'for (const id of ["a","b"]) { const r = document.getElementById(id).getBoundingClientRect(); console.log(id, r.left, r.width); }' > /tmp/img.js
build/litebird --run-script /tmp/img.js /tmp/img.html     # a 0 20 | b 0 0, where a 20 20 | b 0 200
```

## Files

`src/layout/LayoutTree.cpp` (where a replaced box takes its size: the test
`computed.width < 0.0f && computed.width_percent < 0.0f` near line 308),
`src/layout/LayoutBox.cpp` (`resolve_percentages`), the inline layout that
places an image on its line, a suite of its own.

## Described in

CSS 2.1 §10.3.2 and §10.6.2 (inline replaced elements), §8.3 (margins);
the trial of #892 in the watch of 7 December (#898).
