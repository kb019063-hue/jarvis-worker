# A `mask-image` that is no image is kept as it was written

**Done in Phase 1136** (`docs/phases/1136-a-mask-image-that-is-no-image-is-refused.md`,
`docs/findings/1136-a-mask-image-that-is-no-image-is-refused.md`).

`el.style.maskImage = 'bogus'` — and the same through a style rule's style
object and through a declaration in a sheet — was kept as written, so
`style.maskImage` answered `bogus` and `getComputedStyle(el).maskImage`
answered `bogus`, where Chromium 158 refuses the value and leaves the property
as it was. Measured on 15 December 2026 against Chromium 158.0.8127.0:

| asked after `style.maskImage = 'bogus'` | Chromium 158 | before |
| :--- | :--- | :--- |
| `style.maskImage` | what it was before (`''` when it had none) | `bogus` |
| `getComputedStyle(el).maskImage` | what it was before (`none` when it had none) | `bogus` |
| `style.cssText` | what it was before | ends with `mask-image: bogus;` |

`mask-image` is among the properties the style object knows
(`src/js/DomStyleBindings.cpp`), and nothing asked whether what is written
to it is `none`, an image or a list of them.

`normalize_mask_image` now reads the value as `none` or as a comma-separated
list of layers, each layer being `none`, an `attr(…)` reference or one image
function from `is_image_function` (`url`, the gradients and their
`repeating-` forms, `image-set`, `-webkit-image-set`, `image`). `url()` with
nothing in it is a reference and is kept as `url("")`; a `url(` that the end of
the input closes is kept and reads back closed (`url(a.png` and
`url("a.png` both give `url("a.png")`), as the image properties beside it do; a
gradient with no arguments is refused; one layer holds one reference, so
`url(a.png) url(b.png)` is refused while `url(a.png), url(b.png)` is kept. A
value that fails the check makes `normalize_value` answer false, and the
declaration is dropped whole — the property keeps what it held, which is the
browser's behaviour. The dispatch sits before the `mask` one, and `mask`'s
layer parser already ends by asking `normalize_value("mask-image", …)` for its
list, so the shorthand's image list is checked by the same call; `mask: none`,
`mask: none, none` and `mask: url()` are unchanged.

**Landed with #1134 under the same rule, 15 December 2026** (Snipe:
`-webkit-mask`, `-webkit-mask-image` and `-webkit-mask-repeat` are the
other names of `mask`, `mask-image` and `mask-repeat`). Until #1134 the
name `-webkit-mask-image` was unknown, so `-webkit-mask-image: bogus`
set nothing, which is the browser's answer, by accident. #1134 makes it
`mask-image`, and `bogus` is kept as this row says: 2 lines of the page
`wm` are lost at `84b691d`. After `setProperty('-webkit-mask-image',
'bogus', 'important')` the priority reads `important` and the text
`mask-image: bogus !important;`, and in `-webkit-mask-image: bogus;
color: red` the first item is `mask-image` of 2, where the browser has
nothing set and `color` of 1. The control is the same two by the plain
name on `main`. The page has 260 lines; 138 are mended. The page, the
control and the counts are in the note 7750815346 in #1134.

## Files

`src/js/DomStyleBindings.cpp` (`normalize_mask_image`, the `mask-image`
dispatch in `normalize_value`), `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp`

## Described in

CSS Images 3 §2.3 (`mask-image`: `none | <image>#`), §3.1 (`<image>`: an
image function or a `url()`), §3.2 (`<image-set()>`); CSS Masking 1 §3.3
(`<mask-layer>`), §4.1 (`<mask-reference>`); `tests/suites/1100-mask-shorthand.cpp`,
whose `mask: url()` case is the precedent for `url()` being kept.

## Note

Found by the landing session on 15 December 2026 on the page that tried
#1100 (the `mask` shorthand sets `mask-image` and `mask-repeat`; Snipe),
and older than it: `main` at `808034d` answers so without #1100. Until #1100
`style.mask` answered the text written to it whatever its longhands held, so
after `mask = 'linear-gradient(red, blue) round'` and then `maskImage =
'bogus'` it still read the first text — the browser's answer, by accident.
#1100 reads `mask` from its two longhands, and with `bogus` in one of them
there is no shorthand to read. The page's counts are in the note of 15
December in #1100 that says it holds.
