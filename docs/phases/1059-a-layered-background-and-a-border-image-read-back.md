# Phase 1059 — a layered `background` and a `border-image` read back

Row 106's two defects, both on the read-back of a shorthand that its longhands
already carried: a layered `background` echoed the text it was stored with
(relative urls and all), and a `border-image` was not read back at all. Both
references compose these shorthands from their longhands; this phase does the
same. Measured against jsdom 31.0.0 and Chromium 158.0.0 on a page whose base
is `http://example.test/dir/`.

## What was wrong, and what the references answer

| written | this engine, before | jsdom 31.0.0 | Chromium 158.0 |
| :--- | :--- | :--- | :--- |
| `background: url(x.png),url(y.png) red; background-color: blue`, computed `background` | `url(x.png),url(y.png) red` | `url("…/x.png"), url("…/y.png") rgb(0, 0, 255)` | `url("…/x.png") repeat scroll 0% 0% / auto padding-box border-box, rgb(0, 0, 255) url("…/y.png") repeat scroll 0% 0% / auto padding-box border-box` |
| the same, computed `background-image` | `""` | `url("…/x.png"), url("…/y.png")` | the same |
| the same on a `style` attribute, declared `background` | `""` | `url("x.png"), url("y.png") blue` | the same |
| `border-image: url(img.png) 30 round`, declared | `""` | `url("img.png") 30 round` | `url("img.png") 30 / 1 / 0 round` |
| the same, computed | `url("…/img.png") 30 round` | `url("…/img.png") 30 round` | `url("…/img.png") 30 / 1 / 0 round` |
| `border-image: url(img.png) 30`, declared and computed | `""` / `url("…/img.png") 30` | `url("img.png") 30` / `url("…/img.png") 30` | `url("img.png") 30 / 1 / 0 stretch` / the same |
| `border-image-source/-slice/-repeat` set one at a time, computed `border-image` | `""` | `url("…/img.png") 30 round` | `url("…/img.png") 30 / 1 / 0 round` |
| `border-image: url(img.png) 30 fill / 2px / 3px round space`, declared and computed | `""` / `url("…/img.png") 30 fill / 2px / 3px round space` | `url("img.png") 30 fill / 2px / 3px round space` / the computed with absolute url | the same as jsdom |
| `border-image: none` | `none` (already) | `none` | `none` |
| `border-image: url(img.png) 100%`, declared | `""` | `url("x.png")` | `url("x.png")` |
| `border-image-width`, `border-image-outset` of a box that set only three of the five longhands | `""`, `""` | `1`, `0` | `1`, `0` |

The two references split on one thing: where Chromium 158.0 fills the reset
parts into the full form (`url("img.png") 30 / 1 / 0 round`), jsdom 31.0.0
writes the shorter `url("img.png") 30 round`. The full form is what reads back
in full — the row's demand — and it is what both write when every part is
written (`url("img.png") 30 fill / 2px / 3px round space`, word for word).

## What changed

`src/js/DomStyleBindings.cpp`:

- **The layered `background` grammar** (`expand_inline_shorthand`): the value
  splits on its top-level commas into one layer per comma and each layer is
  parsed as the one-layer grammar always did; the longhands hold one comma
  slot per layer. `<bg-color>` is the final layer's alone — in an earlier
  layer it is a parse error and the declaration is dropped, as both
  references drop it. The same expansion answers the longhand reads of a
  stored shorthand (`expanded_longhand` runs it), so `background-image` of a
  layered declaration computes to the absolute urls of both references.
- **The `border-image` grammar** (`parse_border_image`): `<source> || <slice>
  [ / <width> [ / <outset> ] ]? || <repeat>` (CSS Backgrounds 3 §6), each
  part checked against its own longhand's grammar, the source and the repeat
  taken out wherever they are written. It replaces an expander that took only
  `none`, which is why every other shorthand was dropped at the `style`
  attribute and the CSSOM setter alike.
- **The two read-backs** (`serialize_inline`, `computed_value`): a `border-image`
  is composed from its five longhands — the source alone when every other part
  sits at its reset value (both references read `border-image: url(x.png) 100%`
  as `url("x.png")`), the full form when one is written, `none` on the computed
  side when the source is `none`, and the declared shorthand `''` when the
  longhands were set one at a time (both references leave it so, as they leave
  `columns`). A layered `background` composes one layer at a time in the order
  the one-layer form has used since Phase 934 (Chromium 158.0's order), the
  colour the final layer's, and a longhand list shorter than the image's
  repeats to the layer count (CSS Backgrounds 3 §2.1).
- **The five `border-image` initials** (`initial_value`): `none`, `100%`, `1`,
  `0`, `stretch`. They were the only gap in the table — `borderImageWidth` of
  a box with no `border-image` answered `""` where both references answer `1`,
  and the composition above needs the same values the row's targets quote
  (`… 30 / 1 / 0 round`).

## Verification

`tests/suites/1059-a-layered-background-and-a-border-image-read-back.cpp`
holds the strings above: the ones both references agree on word for word, and
Chromium 158.0's where they split (jsdom's shorter forms named beside them,
the pattern suite 934 set). Suite 934's `#layer` pin — the stored-text
fallback — moved to the composed form and its comment says why; its other
pins did not move. `make test` runs 973 suites green.

## What is still open

- A layered shorthand whose layers are gradients, or whose positions are the
  keyword form, takes the fallback read-back — the same normalization gap the
  one-layer form has ("gradients and keyword positions need their own
  normalization", the composer's own note), the family of
  [task 910](../tasks/910-a-background-read-after-a-later-colour-shows-the-colour-alone.md).
- An invalid layered declaration that the cascade keeps (`background: red,
  url(x.png)`, a colour in an earlier layer) is dropped from the declared
  side as both references drop it, but the computed value still echoes its
  text where both answer the box's untouched value. That is its own row:
  [task 1059](../tasks/1059-an-invalid-background-declaration-is-echoed.md).
