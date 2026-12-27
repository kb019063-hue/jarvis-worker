# Finding 1418 — The cascade read the fit and the painter ignored it

- **Phase:** [1418 — `object-fit` and `object-position` paint](../phases/1418-object-fit-and-object-position-paint.md)
- **Task:** [An image takes no margin, and a percentage in its width is dropped](../tasks/898-an-image-takes-no-margin-and-no-percentage-width.md) (row 118)
- **Suite:** `tests/suites/1418-object-fit-and-object-position-paint.cpp`
- **Date:** 2026-12-24

## What a page saw

Row 118's last open line: "`object-fit` and `object-position` paint nothing
differently yet." Measured on 24 December against Chromium 158.0.0 with
`tools/watch/chrome.sh --files` — a page of an 80x20 picture (red to x60,
blue after) in 160x160 boxes, sampled at42 points Chromium answered:

```html
<div style="width:160px;height:160px;background:#ddd">
  <img src="80x20.png" style="width:160px;height:160px;object-fit:contain">
</div>
```

```text
                        Chromium 158     here before    Phase 1418
contain, the letterbox    gray at (10,10)  red           gray
cover, centered           red everywhere   half/half     red everywhere
none                      intrinsic80x20   stretched     intrinsic80x20
scale-down (= none)       intrinsic80x20   stretched     intrinsic80x20
contain + position 0% 0%  band at the top  no movement   band at the top
cover + position 100%     all blue         half/half     all blue
```

Seven of the first21 samples were wrong; every one of them was the
painter stretching the picture to the content box regardless of the
declaration. The cascade was innocent: `getComputedStyle().objectFit`
answered `contain` and `.objectPosition` answered `50% 50%` before this
phase, in both engines.

## Why the value never reached the painter

`object-fit` and `object-position` were in `all_longhands()` — the
cascade iterated them — but `apply_longhand` had no branch for either,
so the matched declaration fell through and was dropped: `ComputedStyle`
had no field to hold it, and the painter reads styles, not declarations.
The fix gives both properties their home (`ObjectFit` enum, the
`BackgroundComponent` pair `object-position` shares with
`background-position`) and one branch each, then reads them at the
image's two emission sites.

## Why the placement is the background's algorithm

CSS Images 3 §4.3 defines `object-position` on the same model as a
background's first tile: the fit sizes the picture, the position moves it
through the leftover space, a percentage of the free space with the
keyword positions at 0% / 50% / 100%. The paint file already had that
offset (it places `background-position`'s first tile), so the new helper
`place_object_image` reuses the same arithmetic:

- `fill` — the picture stretched to the box (what the engine painted
  for every value before, and still paints for the initial value);
- `contain` / `cover` — one scale, `min` / `max` of the box's two
  ratios;
- `none` — the intrinsic size; `scale-down` — whichever of `none` and
  `contain` scales down less;
- a fit that makes the picture larger than the box (`cover`, an
  intrinsic `none` that does not fit) is clipped to the content box,
  which is what the box does with its picture; the offset against a
  negative free space aligns near edge, middle or far edge, so the crop
  moves with the position.

Both emission sites take it — the inline fragment's image and the block
image node — because a picture on a line and a picture as a block are
the same replaced element in two trees.

## What the suite holds

42 samples, every one a Chromium pixel measured on this page whole, at
each box's own coordinates (`box_of` plus an offset, so the expectations
do not depend on where the boxes land): the nine `object-fit` /
`object-position` block rows, three inline pictures on their lines (the
fragment path), `scale-down` against a picture where contain scales
down, `none` against a picture bigger than the box (the clip),
`object-position: left top` and `object-position: 20px 10px` (a length
offset against a box the fit already fills).
