# Phase 1262 — Keep each border colour on its own edge

**Finding:** [Finding 1262](../findings/1262-one-colour-field-painted-all-four-edges.md)

`ComputedStyle` stored one `border-color` for the whole ring while `border-width` and `border-style` were already one value per edge. Whichever colour declaration the cascade applied last therefore painted all four edges: a box with `border-top: 6px solid #cc2222; border-left: 6px solid #2244aa; …` painted entirely in the fourth colour Chromium 158 measured **2,868** differing pixels on a two-box page, and a collapsed table whose cells had blue sides and red top/bottom painted its sides red (**288** differing pixels) because the collapsed-border resolver read the same single field for every side. `getComputedStyle` already answered each longhand correctly — the declarations were always per-edge; only the used value that painting and the resolver read was not.

## What changed

- `ComputedStyle::border_color` is now `EdgeColors`, one colour per edge parallel to `border_width` and `border_style`, with `operator==` and `is_uniform()` on `EdgeColors`. The `border` shorthand colours all four edges; a `border-*-color` longhand writes its own edge; `border-color`'s one-to-four split continues through `expand_shorthand` into the longhands. Hashing and transition lerping follow the four edges.
- The collapsed-border resolver reads the candidate's own side: a vertical line takes the cell's `left`/`right` colour (direction-aware), a horizontal line its `top`/`bottom`, and the perimeter loop takes the side's colour through a new `edge_color` helper beside `edge_width`/`edge_style`. The table's and the rows' paint overrides carry the four colours straight through instead of wrapping a single one.
- `DrawBorderCommand` carries the four colours: a non-uniform ring sets `edge_colors` (the field collapsed tables already used) beside the single `color`, which holds the top edge for consumers that read one; a uniform ring behaves exactly as before. The native-button grey check asks for the uniform grey ring.
- `tests/suites/1262-per-edge-border-colours.cpp` holds the contracts — longhand writes one edge, a later longhand overwrites one edge of a shorthand, `border-color`'s two-value split, the command's four colours, and every collapsed band carrying its own side's colour. The reftest `per_edge_border_colours_paint_their_own_edge` holds the pixels of both boxes.

## Verification

- `make -j2 all`: builds `build/litebird`.
- `make -j2 test`: **1122/1122** engine suites pass and the cross-origin Window/Location and MessageChannel suite passes **114/114**.
- `make render-conformance`: **83/84** render reftests match their reference pixels and the one remaining failure is the recorded RTL inline-order known failure (**84 of 84** accounted for); body-origin pages pass **41/41** and canvas toDataURL checks pass **45,016/45,016**.
- `python3 tools/computed/1262-per-edge-border-colours.py` asks Chromium 158.0.8127.0 and the engine six declaration pages through `getComputedStyle`: **6 of 6** agree, before and after the change (the read-back was never the broken path).
- Pixel probes against Chromium 158 with the reference browser: the four-colour two-box page went from **2,868** differing pixels to **126**, all inside the four corner squares; the collapsed table's blue-sides/red-top page went from **288** to **0**.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass.

## Scope

This measures the used colour of each border edge where a declaration gave it: parsing, computed read-back (already correct), painting, and the collapsed-border resolver. Two border-colour questions remain open and are named by the probes above: an edge no declaration coloured paints the struct's initial black where Chromium paints `currentcolor` (the colour of the element's `color`, **2,325** differing pixels on a `border: 6px solid; color: #ff00ff` page — the resolution needs the cascade's final `color`, which a single applied value cannot know), and the corner square where two border colours meet is split squarely by the bitmap rasterizer where Chromium draws the diagonal (**126** pixels over the four corners of the probe page). Complete CSS 2.1 §8.3 border conformance is not claimed.
