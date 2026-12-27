# The split keeps the parts that parse

**The split keeps the parts that parse.** `margin`, `padding`, `border-width`, `border-style` and `inset` are `<value>{1,4}`, and `border` is `<'line-width> || <'line-style'> || <color>` — each one declaration (CSS Backgrounds 3 §2, §3; CSS Logical 1 §3), so a component the grammar refuses invalidates it whole (CSS Syntax 3 §4.1.4) and a CSS-wide keyword is the whole value, never one side beside another (CSS Cascade 5 §2). Chromium 158 does that on every door: the declaration leaves the cascade, the rule's `cssText` and the style attribute, so an earlier declaration of the same property stands and nothing paints from the invalid value. The engine's one-to-four split copied each token into its side and let `apply_longhand` keep whatever parsed, and the `border` expansion took the last width and the last colour it saw — so the sides that parsed applied and only the rest was lost.

Measured on 7 December 2026 against Chromium 158.0.0, the install `make diff-selectors` uses (`build/reference`), at 800x600. The family probe page (`/tmp/rt1382/probef.html`, 22 boxes; `shot.cjs` renders, `diff.py` counts, `attr3.py` attributes) differed in **9,664** pixels before the change.

## The cascade door

`expand_shorthand`'s one-to-four branch (`src/css/StyleResolver.cpp`) splits `val` into tokens and copies each into its side's longhand. Phase 1344 group-validated `border-color` there and returns false on anything else; the other five names fell straight through to the split, and `apply_longhand`'s parsers keep the previous value for whichever token they refuse.

- `margin: 1px red` and `margin: 1px 2px 3px 4px 5px` beside a `margin-left: 50px`: Chromium drops the invalid declaration and the box's border box begins at 20 + 50; the split wrote `red` (read as zero) into the left over the 50px and took the first four of five — 120 and 352 pixels on their boxes, 3,020 with the `inherit` beside a component of `margin` in the same family.
- `padding: 1px red` beside a `padding-left: 9px`: Chromium keeps the 9px; the split applied `1px` to the top and bottom (the box grew two pixels tall) and read the `red` as zero on the sides — 120 pixels.
- `border-width: 1px nonsense` beside `border-style: solid`: Chromium's width stays `medium`, so a five-pixel ring of the style stands; the split kept `1px` on the top and bottom and zeroed the sides — 384 pixels.
- `border-style: solid dashed bogus` beside a `border-width: 5px`: Chromium keeps the earlier solid on all four edges; the split painted `solid`/`dashed` where it could and read `bogus` as no style — 450 pixels.
- `inset: 1px red` beside `left: 100px; top: 10px`: Chromium reads `left: 100px; top: 10px` — the computed divergence 1344 recorded; the split wrote the `1px` into the top and read the `red` as zero on every side, so the used box slid to `left: 0; top: 1` — 1,800 pixels.
- `border: 1px solid red 2px` and `border: 1px 2px solid red`: two widths are not `<line-width>` at most once; Chromium paints no border, the expansion took the last width it saw and painted a two-pixel red ring — 344 pixels each. `border: none solid` (two styles) and `border: 1px solid red blue` (two colours) are the same rule; `bogus solid` fell into the else-branch and was emitted as a width.

## The style-object doors

The style object expands a shorthand in `expand()` for the rule and attribute path and in `expand_inline_shorthand` for the style object's own path (`src/js/DomStyleBindings.cpp`); a rule's `style` loads through the inline door. The global-keyword-alone gate, which Phase 1344 left naming `margin` and `border-color`, and the per-component normalization let a keyword beside a component through wherever the name was not one of those two, and the `Side`/`Border` case let `normalize_color` accept `inherit` as the colour of `border: 1px solid inherit`.

- `padding: 1px inherit`, `border-width: 1px inherit`, `inset: 5px inherit`, `border-style: solid inherit` — Chromium's rule is empty for each; the engine kept the declaration (and, on the inline door, the style attribute read back `padding: 1px inherit` where Chromium's is empty). `inset: 1px red` and `border-style: solid dashed bogus` were already refused by the per-component normalization; `inset: 5px inherit` was not, because `inherit` normalizes as a length for any side.
- `border: 1px solid inherit` — Chromium's rule stores nothing; the engine stored twelve longhands (`1px solid inherit` plus the `border-image` defaults) through the inline door a rule's `border` takes, and its element wore a one-pixel black ring where Chromium wears none.
- Row 3's lone keyword is not this defect: `margin: inherit` and `padding: inherit` are one component, stay valid, and split exactly as they did — measured in `tools/computed/1382-box-shorthand-groups.py` (20/20 with Chromium after the change).

## What the fix changed

Eight sites, one rule each:

1. `expand_shorthand`'s one-to-four branch group-validates the five names besides `border-color` before the split — at most four tokens, each against the grammar its longhands read (`box_split_token_valid`), a CSS-wide keyword only as the whole value — and on anything else `return true` with an empty `out`: the shorthand is recognized and applies nothing, earlier declarations stand. `return false` was not an option: `apply_declaration` falls back to `apply_longhand(shorthand, val)`, whose parsers are lenient and would apply the partial split again.
2. The `border` branch validates before its classify loop: one width (line-width grammar), one style, one colour, a keyword only alone. The loop is untouched and runs only for values the grammar allows, so valid inputs behave exactly as before.
3. `apply_longhand`'s four `border-*-width` longhands read `thin`/`medium`/`thick` as 1px/3px/5px (CSS Backgrounds 3 §3) where `parse_length`'s unknown-unit path returned the number as pixels or zero — the used ring of a valid `border-width: thin` is now Chromium's one pixel.
4–6. The global-keyword-alone gates widen: `expand()`'s `FourSides` case to every name of the family it serves, `expand_inline_shorthand`'s eight-name branch to every name of its family, and `Side`/`Border` in both doors refuse a keyword beside a component.
7. `expand_inline_shorthand`'s `border` branch refuses it too — the door a rule's `border` takes.
8. `decompose`'s `inset`/`scroll-margin`/`scroll-padding` branch validates each part and the keyword-alone rule, closing the parts path no other gate reaches.

The validation mirrors what the longhand parsers and `normalize_value` accept, so every valid control stays pixel-identical, and the lone keyword — row 3, which this phase must not move — passes as the whole value and splits unchanged.
