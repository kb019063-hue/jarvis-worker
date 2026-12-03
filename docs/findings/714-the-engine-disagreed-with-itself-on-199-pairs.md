# Finding 714 — the engine disagreed with itself, on 199 pairs of upstream pages

**Severity:** one inconsistency between two paths of one component, three
paint defects, one unimplemented value family, and 199 pinned pairs of
web-platform-tests pages this engine paints apart where the standard says the
two pages must be the same picture. Nothing here is new; all of it is
unmeasured, which is why it took a corpus nobody here wrote to say so.

**Evidence:** `make reftests`, `tests/wpt-reftests/` at
`web-platform-tests/wpt d4717eda0cb8`, 800×600, both halves rendered by
`build/litebird --render-png`, pixels compared exactly. `--explain <test>`
prints what is below for any pair; the four numbered items are the ones read
through to a cause, and they are 55 of the 199.

| pairs | family | what the two pages paint |
| :--- | :--- | :--- |
| 23 | `css-color/deprecated-sameas-*` | the test is red where the reference is not |
| 13 | `css-backgrounds/background-size-*` | the image is placed at a different scale |
| 14 | `css-color/rec2020-*`, `at-color-profile-001` | no colour management to disagree *with* |
| 12 | `css-backgrounds/background-clip-*` | red shows where green should cover |
| 12 | `css-backgrounds/box-shadow*` | the shadow is painted, and not as wide as it should be |
| 7 | `css-backgrounds/background-origin-*` | the same image, painted from the wrong corner |
| 5 | `css-backgrounds/background-repeat-space-*` | the tiles are spread with a different spacing |
| 5 | `css-color/hsl*`, `hsla-clamp-negative-saturation` | a box is painted *nothing* where it should be painted a colour |
| 4 | `css-color/tagged-images-*`, `untagged-images-001` | the image's `iCCP` profile is not read |
| 3 | `css-backgrounds/background-color-body-propagation-*` | the body's background does not reach the canvas |
| 3 | `css-color/currentcolor-*` | `currentColor` resolved once, not per element |
| 111 | 103 further clusters, mostly of one pair | named in `ledger.txt`, and not yet read |

## 1. A declaration `@supports` accepts and the style resolver drops (23 pairs)

```
@supports (color: ActiveBorder) { .test { background-color: ActiveBorder } }
```

Proved against the binary, not inferred: on a red page, `background:
ButtonBorder`, `background: ActiveBorder` and `background: ThreeDShadow` each
leave the pixel **red** — the declaration is dropped as invalid — while
`@supports (color: ActiveBorder)` answers **true** and applies its block, since a
probe page with that pair turns green. `CssParser::supports_declaration` judges a
declaration acceptable and `StyleResolver` will not paint it, so the two paths of
one component disagree about the same nine characters. `deprecated-sameas-001`
to `-023` are all the same test: each paints a box in a system colour next to a
box in the colour that system colour is supposed to *equal*, and the reference
paints one colour. The engine shows red where the reference shows white, because
the red was the fallback and the fallback is what is left.

This is one table of values, not twenty-three bugs. The deprecated system colours
are `ActiveBorder`, `ButtonFace`, `ButtonShadow`, `ButtonText`, `CaptionText`,
`FieldBackground`, `Highlight`, `InactiveBorder`, `Menu`, `ThreeDShadow` and 18
more, and CSS Color 4 says a user agent may treat them all as `unset` — which
would make `@supports` answer false as well, and the pairs agree. Either answer
is fine; disagreeing with itself is not.

## 2. `hsl()` with a component outside its range is dropped, not clamped (5 pairs)

`hsl-009.html` sets three boxes to the same washed blue by three spellings —
`.ref` by `color(srgb 0.462304 0.462304 1.556896)`, and two by
`hsl(60deg, 5701%, 100.96%)` and its space-separated form. The reference paints
192×192 of (143,165,255). The test paints that blue for **its `color()` box**
(the value parses) and paints **nothing at all** for the two `hsl()` boxes:
`255,255,255` where the reference has colour, in rows 121 to 217. CSS Color 4
clamps: S of 5701% is 100%, L of 100.96% is 100%, and the result is the box the
reference paints. `hsl-010`, `hsl-011`, `hsl-clamp-negative-saturation` and
`hsla-clamp-negative-saturation` are the same three numbers with a different
sign, so this is one range check in the `hsl()`/`hsla()` parser, and the engine
already has the clamp where it needs it — `color()` shows that.

Worth naming because the shape of the failure is the shape of this whole oracle:
an *invalid-looking* value that is legal, painted as *no declaration*, is
indistinguishable from an unimplemented feature — which is why the pair list, not
a per-test pass rate, is what the ledger keeps.

## 3. `background-clip`'s initial value clips to the padding box (12 pairs)

`background-clip-002` is the initial value: a green box with a transparent
1-pixel border, over a red box of the same size, and the reference is a green
160×160 square. The standard says the background is painted clipped to the
**border box**, so the green must cover its own border's area; the engine paints
red at (8,36) and on — the green stops one pixel short, exactly where the
transparent border begins. `background-clip-003` to `-010`, the
`css3-background-clip-*` set and the `*-with-border-radius-*` ones are the same
question with other boxes and with rounded corners, and `background-origin-*`
(7) is the painting-position half of the same clause. The two are neighbours in
`StyleResolver`'s background path, and it is worth looking at whether the border
is subtracted from the wrong side of it once.

## 4. A PNG's colour profile is not read (4 pairs)

`tagged-images-001.html` paints `support/swap-990000-iCCP.png`, a 100×100 image
whose stored pixels are `#990000` red and whose `iCCP` chunk is a v2 ICC profile
that swaps red and green. WPT expects the *profile* to be honoured, so its
reference `009900-image-ref.html` is a green square; the engine paints
`153,0,0` — the stored pixels, which is what an engine with no colour management
always paints. Three more in the family, including `untagged-images-001`, which
tests the opposite case: an image *without* a profile must be treated as sRGB.

This one is not a bug to fix in a hurry — colour management is a subsystem, and
the corpus is not the place to decide whether Litebird wants one. It is a bug to
*record*: `tests/wpt-reftests/README.md` leaves out any test whose point is glyph
rasterisation because the engine and its reference would share the wrong glyphs;
the same argument does not apply here, and the pair stays red so that the day a
profile is read, this line leaves the ledger and says so.

## The other 144

`background-size` (13) and `background-repeat-space` (5) are the two families
where the difference is a *few* pixels of placement rather than a box painted
nothing — `background-repeat-space-1a` samples the same ramp of greens at every
x, but the ramp is shifted by a couple of pixels, which reads as a rounding rule
in the spacing rather than as `repeat-space` being missing. `box-shadow` (12)
paints a shadow whose reach differs by ~100 units. `rec2020-*` (14) wants wide
gamut. These are named in `ledger.txt` by their pair, and each is worth a
`--explain` and an hour; the finding stops where the reading stops.

