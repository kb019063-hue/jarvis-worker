# 1173. The nineteen longhands of `font` were handed out in an order of the engine's own

Row `docs/tasks/814-font-sets-six-longhands-not-nineteen.md` said that a
`font` shorthand sets six longhands where jsdom 31.0.0 and Chromium 158 set
nineteen. On `main` `ad47f92` that first half is long since mended: Phase 1032
set all nineteen and gave each of the twelve the shorthand does not spell its
reset value (`tests/suites/1032-the-font-shorthand-sets-nineteen-longhands.cpp`).
What was left of the row was the second half, the one the task file's note
calls "a question with an answer": **the order**.

Measured on the page `fo` (15 lines, Chromium 158 via `tools/watch/chrome.sh`,
`main` and this head by `tools/watch/try.sh`), the disagreement is a single
one, and it is in two places at once:

```
italic 12px serif => 19 | font-style,font-variant-caps,font-variant-ligatures,...
```

`font_longhands()` built the nineteen as `font-style`, then the seven of
`font_variant_longhands()` (ligatures, alternates, caps, numeric, east-asian,
position, emoji), then the six the shorthand cannot spell. It is a reasonable
reading of CSS Fonts 4 §6.2 and it is not the browser's order. Chromium 158
hands the nineteen out as:

| | | | |
| ---: | :--- | ---: | :--- |
| 1 | `font-style` | 11 | `font-feature-settings` |
| 2 | `font-variant-caps` | 12 | `font-variation-settings` |
| 3 | `font-variant-ligatures` | 13 | `font-variant-position` |
| 4 | `font-variant-numeric` | 14 | `font-variant-emoji` |
| 5 | `font-variant-east-asian` | 15 | `font-weight` |
| 6 | `font-variant-alternates` | 16 | `font-stretch` |
| 7 | `font-size-adjust` | 17 | `font-size` |
| 8 | `font-language-override` | 18 | `line-height` |
| 9 | `font-kerning` | 19 | `font-family` |
| 10 | `font-optical-sizing` | | |

The six resets are not after the nineteen, as the engine had them: they sit
between `font-variant-alternates` and `font-variant-position`, so the seven
`font-variant-*` longhands are not contiguous in the block either. The order is
visible twice, and both were wrong:

- **`style[i]` / `style.item(i)`**: a `font` shorthand expands into nineteen
  declarations in this order, so a script that walks `style` walks them in it.
- **the order a cssText that can no longer be one `font` lists them in**: with
  `font: italic 12px serif; font-kerning: none` the block is expanded, and
  Chromium writes `font-style`, then `font-variant` (its seven collapsed),
  `font-size-adjust`, `font-language-override`, `font-kerning`,
  `font-optical-sizing`, `font-feature-settings`, `font-variation-settings`,
  `font-weight`, `font-stretch`, `font-size`, `line-height`, `font-family`.

The cause is that one vector served two purposes. `font_longhands()` is the
order the block is *stored and listed* in; `take_apart` and the two serializers
that read a stored block back (`serialize_inline`, `serialize`) indexed that
same vector by position, thirteen places apart, and `font_variant_text` takes
its seven in `font_variant_longhands()` order. Reordering the vector alone would
have moved every value to another property name, which is why the phase moved
the emission order, the vector, and the four positional reads together.

Measured on the page `fo`, 15 lines, `main` `ad47f92` against this head: **main
13 lines wrong, with it 3; mended 10, LOST 0**, and by case **main 2 of 15 as
the browser has them, with it 12, LOST 0**. What the three are is in the phase
file.
