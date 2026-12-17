# Phase 1173: The `font` shorthand hands its nineteen longhands out in the browser's order

Row `docs/tasks/814-font-sets-six-longhands-not-nineteen.md`, [finding 1173](../findings/1173-the-order-was-the-engine-s-own.md).

## What was wrong

The row was written in Phase 814 and its first paragraph says a `font`
shorthand sets six longhands where the references set nineteen. That half
was mended by Phase 1032 and the row's text was never changed; what the
row still held is its note's claim that the nineteen's *order* is "a
question with an answer". Measured against Chromium 158 it was not the
browser's answer: `font_longhands()` returned `font-style`, the seven of
`font_variant_longhands()`, then the six the shorthand cannot spell, and
that order is what `style[i]` answers and the order an expanded cssText
lists the nineteen in. Chromium puts `font-size-adjust`,
`font-language-override`, `font-kerning`, `font-optical-sizing`,
`font-feature-settings` and `font-variation-settings` between
`font-variant-alternates` and `font-variant-position`.

## What changed

`src/js/DomStyleBindings.cpp`:

1. **`font_longhands()`** is written out whole, in the browser's order
   ([finding 1173](../findings/1173-the-order-was-the-engine-s-own.md),
   the table). It can no longer be built from `font_variant_longhands()`:
   the seven are not contiguous in `font`'s block.
2. **`take_apart("font")`** emits the nineteen in that order, picking the
   seven `font-variant-*` values out of the array it parses by name (that
   array keeps `font_variant_longhands()`' order, which is `font-variant`'s
   own). The system-font path already walked `font_longhands()`, so
   `font: caption` follows without a line of its own.
3. **The two serializers that read a stored block back** (`serialize_inline`
   and `serialize`'s `font` branch), which indexed the values by position,
   are re-indexed: the seven of `font_variant_text` are now picked by name
   order out of the block, the six resets are `values[6..11]`, and
   `font_text` is given `values[14]` (weight), `[15]` (stretch), `[16]`
   (size), `[17]` (line height) and `[18]` (family).
4. **Phase 1032's suite** (`tests/suites/1032-…cpp`) asserted the engine's
   own order in the one expanded-cssText case, with a comment saying no
   lane graded it. It is graded now, and the case is written to Chromium's
   order.

No value moved to another property: the suite asserts the nineteen through
`getPropertyValue` by name as well as through the order.

## What it was measured with

The page `fo` (`/tmp/fo`, 15 lines): the element door (`setProperty`,
`cssText`, `item(0|6|12|18)`), the values a `small-caps bold 12px/14px
serif` sets, a block expanded by a later `font-kerning` and by a later
`font-stretch` that collapses it back to one `font`, a removed
`font-kerning`, the rule door (a stylesheet's own declaration list),
`font: caption`, and `font-variant` alone as the control that this phase
does not touch. Chromium 158 answers read whole with `tools/watch/chrome.sh`;
`main` and this head compared with `tools/watch/try.sh`.

| | lines | wrong on `main` | wrong with it | mended | lost |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `fo` | 15 | 13 | 3 | 10 | 0 |

By case: **main 2 of 15 as the browser has them, with it 12, LOST 0.**

The suite is `tests/suites/1173-the-font-shorthand-hands-its-nineteen-out-in-the-browsers-order.cpp`
(seven doors, the strings transcribed from the page); `make test` passes all
1057 engine suites, and the conformance counts are unchanged from `main`:
DOM tree 1973/1973, JS 1154/1158, DOM 678/678, URL 1188/1188, XML 1718/1718,
WPT 9570/9824 with the same 254 listed, diff-trees 1500 pages and 0 differ.

## What is still open

Three lines of `fo` differ from the browser still, and none of them is the
order of `font`'s block:

1. **`font: caption`** — a system font declares none of the nineteen and
   the block lists them in `font_longhands()`' order, each answering `""`;
   Chromium lists the same nineteen empty declarations in another order of
   its own (`font-style`, `font-variant-ligatures`, `font-variant-caps`, …,
   `font-family`, `font-optical-sizing`, …, `font-language-override`). Every
   value is `""` and `font` reads `caption` on both; the difference is a
   browser-internal order of a block whose declarations are all empty.
2. **`font-variant: small-caps` alone** — the seven are listed in
   `font_variant_longhands()`' order (ligatures, alternates, caps, numeric,
   east-asian, position, emoji), which is the order CSS Fonts 4 §6.11 writes
   the shorthand's value in; Chromium 158 lists them in its own order
   (ligatures, numeric, east-asian, caps, alternates, position, emoji). That
   is `font-variant`'s row, not `font`'s, and this phase leaves it.
3. **A later declaration in a stylesheet** — `#s { font: 12px serif;
   font-kerning: none }` puts `font-kerning` last in Chromium and in its
   canonical slot here. Chromium keeps a parsed declaration list whole and
   expands the shorthand where it stands when it is asked for `cssText`, so
   a later declaration is written after the whole block; this engine expands
   at parse time, and the later longhand takes its slot.
