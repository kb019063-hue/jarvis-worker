# Phase 1000 — a computed `background` composes every longhand, on every layer

Task: `docs/tasks/910-a-background-read-after-a-later-colour-shows-only-the-colour.md`.

Phase 934 taught a computed `background` to compose its longhands for one layer
whose image was a `url()` or `none` and whose position was two numbers. It left
four things open, and this closes them: a list of layers, a gradient, a keyword
position, and a `background` that never named anything but a colour. The
reference for every string below is Chromium 158, measured by
`tools/computed/background_override_probe.py`; jsdom 31 serialises the shorthand
shorter and is not the shape this reads back.

## The rule

A shorthand's computed value is the computed value of **every** longhand it
covers (CSSOM §6.7.1). `background` covers three lists — image, position/size,
repeat, attachment, origin and clip, one entry each per layer — and one colour.
The colour is the one component that paints behind all the layers, and it is
written with the **bottom** layer, the last (CSS Backgrounds 3 §2.10.3).
Chromium's order inside a layer is colour, image, repeat, attachment,
position / size, origin, clip, and the layers are joined by `, `:

```
background: linear-gradient(red, blue) yellow; background-color: green
  rgb(0, 128, 0) linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))
  repeat scroll 0% 0% / auto padding-box border-box

background: url(x.png), url(y.png) red; background-color: blue
  url("x.png") repeat scroll 0% 0% / auto padding-box border-box,
  rgb(0, 0, 255) url("y.png") repeat scroll 0% 0% / auto padding-box border-box
```

Nothing in the composition reads the declaration's own text. Every component is
the winning computed longhand, which is what makes a later `background-color`,
`background-image` or `background` show through — the defect the task names. The
stored-text fallback (`background_color_overrides` and the old single-layer
branch in `resolved()`) is gone; so is the pre-1000 rule that a `background`
answer was the colour alone when every other component was at its initial value.

## What the work is

Four things in `src/js/DomStyleBindings.cpp`:

1. **Layers are expanded, not refused.** `background_layer()` parses one
   comma-separated segment exactly as the old single-layer expander did, with one
   new argument: whether the layer may carry the colour. A layer above the bottom
   that writes one is refused rather than silently dropped, so a stray colour is
   not half-understood. `background` is no longer in the set of shorthands whose
   expansion fails on an unquoted comma; the longhands are written one entry per
   layer, joined with `, `, and the colour stands alone below them.
2. **The longhands are answered per layer.** `resolved()` gained
   `background-image` and `background-position` branches. A gradient's colours
   are *computed* colours (`linear-gradient(red, blue)` is
   `linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))`, CSS Images 3 §3.1); a
   stop position, an angle and an interpolation hint keep their text. A position
   computes its keywords to percentages (§2.4): `center` is `50% 50%`, `right
   10px` is `100% 10px`. The two axes are not interchangeable — `left`/`right`
   are horizontal and `top`/`bottom` vertical — so a lone `bottom` is
   `50% 100%`, and the `bottom center` a lone `bottom` is stored as is reordered
   to horizontal first. That last point was a defect this phase nearly shipped:
   the first implementation mapped `bottom` to `100% 50%`, and the probe caught
   it on the case the suite did not yet ask.
3. **The composition itself.** `computed_background()` reads the eight longhands
   as computed values, splits the list-valued ones on top-level commas, and
   emits one `colour image repeat attachment position / size origin clip` per
   layer. A list shorter than the list of images repeats across the layers, the
   way `background-clip` already cycles in the cascade; a component that
   resolves to nothing makes the whole answer `''` rather than a guess.
4. **The old fallbacks go.** `background_color_overrides()` — the function that
   answered "is this stored text still the colour?" — has no caller and is
   removed. The `#reset` and `#color` cases that used to read the colour alone
   now read `rgb(0, 0, 255) none repeat scroll 0% 0% / auto padding-box
   border-box`, which is Chromium's answer.

## Where it is checked

- `tests/suites/1000-a-computed-background-composes-every-longhand.cpp` — the
  component order, a gradient and its stop positions, two layers and five, the
  colour only on the bottom one, a colour-only `background`, a later image
  reset, keyword positions (including the lone `bottom`), longhands written one
  at a time, and a mutation after the read.
- `tools/computed/background_override_probe.py` — **15 of 15 cases now agree
  with Chromium**; the six that differed before were 5, 6, 8, 10, 12 and 14.
  The probe gives all three engines the same page address since Phase 963 made
  a computed `url()` absolute: jsdom and Chromium get `ref.PAGE_URL`, and the
  engine is served the page over a local socket, with a `<base>` so the
  reference and the engine resolve the same relative address. Before that the
  engine read the page at `file:///tmp/...` and the probe read eleven
  differences that were nothing but the base.
- `tests/suites/934-computed-background-color-override.cpp` — two assertions
  that pinned the old fallbacks (`#layer`, `#gradient`) and two that pinned the
  colour-only answer are updated to the strings Chromium gives, with the reason
  in the file.
- The reftest corpus is unchanged at 362 agreeing of 502, and the ledger is
  exact, so no painted pixel moved.

## The send-back: a layered write cut to one image

The Lander's trial of the first head found 17 answers the base got right and the
phase got wrong, all four cases of one shape: a two-layer `background` written
through `setProperty`, then `setProperty('background-image', 'none')`. The
second write leaves the block's lists at two entries while the image list is
one, and the attribute's collapse wrote a shorthand with two layers and no
image:

    background: left top / 20px 30px repeat-x, right bottom / cover no-repeat blue;

A layer carries exactly one image, so that text re-parses as *two* `none`
images. The element then answered `background-image: none, none` and two entries
in every list where Chromium 158 answers one. Three seams were wrong:

- The collapse in `serialize_inline` put back a layer for every list entry even
  when there was no image to carry it. It now refuses to write text whose layer
  count exceeds the image count; the attribute falls back to per-longhand
  output, which re-parses to the same longhands.
- A list cut by `background_list_for_images` was returned as raw text, before
  the property's own branch computes it. A single entry escaped the
  keyword-to-percentage rule, so `background-position` read `left top` where
  Chromium reads `0% 0%`. The cut value is now computed like any single value.
- The stylesheet cascade's `background` expansion kept only the colour, so a
  sheet's `background-image` was never seen by the computed layer count. It now
  expands the layers through the same inline shorthand table as the inline door.

Measured on a 600-case board -- 10 background values x 10 overrides x 3 doors
(inline attribute, `setProperty`, stylesheet rule) x importance, 13 answers
each, 7,800 lines -- against a build of `origin/main` and Chromium 158:
**873 answers the base got wrong now agree with Chromium, and 0 that the base
got right disagree.** The first head mended 780 and lost 17; before the
round-trip guard the local board read 856 mended and 11 lost.

## Where it is checked (send-back)

- `tests/suites/1000-a-layered-background-cut-to-one-image-reads-one-layer.cpp`
  — the two-door layered write, every one of the eight longhands, the attribute
  not claiming two layers, and the author-written image-less two-layer
  shorthand still reading two layers. Every string is Chromium 158's, measured
  by hand through `tools/selectors/select_ask.cjs`, which is how the first
  version of this test's `background-size` expectation was found to be wrong
  (`20px 30px`, the top layer's size, not the initial `auto`).
- The probe still agrees on all eight longhands in all fifteen cases; the
  600-case board is the wider check the send-back asked for.
