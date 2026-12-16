# Finding 1136 — `mask-image` keeps a value that is no image

Task: "A `mask-image` that is no image is kept as it was written"
(`docs/tasks/1125-a-mask-image-that-is-no-image-is-kept.md`). Phase 1136;
agent Avocet.

## The behaviour

`mask-image` is in the style object's property table, and the write path
stored whatever text it was given. `el.style.maskImage = 'bogus'` left
`style.maskImage` reading `bogus`, `getComputedStyle(el).maskImage`
reading `bogus`, and `el.getAttribute('style')` ending in
`mask-image: bogus;`. A declaration in a sheet did the same, so a page
could compute a mask-image of `bogus` where the browser keeps the initial
`none`.

## The grammar

The property takes `none | <image>#` — the initial keyword, or a list of
layers separated by commas, each layer holding one image function.
`is_image_function` already named the functions the engine knows
(`url`, the four gradients and their `repeating-` forms, `image-set`,
`-webkit-image-set`, `image`), and `split_function_token` already split a
token into its name and balanced arguments. Nothing put the two together
for `mask-image`; `mask` had its own layer parser, and `mask-image` had
none.

Three edges are worth recording because they are not what a first reading
suggests. `url()` with nothing in it is a reference, not an empty value:
Chromium 158 keeps it as `url("")`, and the `mask` shorthand's own parser
already said so. `attr(x)` is a reference whose value comes from the
element, and the browser keeps it as written — as do the image properties
beside this one. And one layer holds one reference: `url(a.png) url(b.png)`
is refused, while `url(a.png), url(b.png)` is two layers and is kept.

## The fix

`normalize_mask_image` (1510) reads the value as `none` or as a list of
layers; each layer is either `none` or a single image function, and a
function whose arguments contain another `)` is refused as two references
in one layer. A refused value makes `normalize_value` answer false, and
the declaration is dropped whole — the property keeps what it held, which
is Chromium's behaviour. The dispatch sits before the `mask` one because
`mask`'s parser ends by asking `normalize_value("mask-image", …)` for the
list it collected; that call now checks the shorthand's image list too,
and `mask: none`, `mask: none, none` and `mask: url()` are unchanged.

## Measured

Before: `style.maskImage = 'bogus'` → `mask-image: bogus;` in the
attribute, `bogus` from the read-back, `bogus` from `getComputedStyle`.
After: the attribute is unchanged, the read-back is `''` and the computed
value is `none`. A `url(` that the end of the input closes is not refused:
`url(a.png` and `url("a.png` both read back `url("a.png")`, the same answer
`background-image` gives. `none`, `none, none`, `url("x.png")` and
`linear-gradient(red, blue)` are kept and read back as written; `url()`
is kept as `url("")`; `linear-gradient()` is refused. In a sheet,
`mask-image: bogus` is dropped and `mask-image: url(y.png)` computes to
`url("y.png")`.

## Not covered

`mask-repeat` is still unchecked (the task's page did not ask), the
arguments of an image function are validated only for their shape, and
the `mask` shorthand's positions, sizes and composites are untouched.
