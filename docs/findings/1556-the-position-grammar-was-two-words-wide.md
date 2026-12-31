# The position grammar was two words wide

Four defects, one shape: every reader of a `<position>` in the background
family knew the two-word forms and quietly dropped or mangled the rest, while
the grammar had allowed three and four since CSS Values 4 §5.4.1 and the
browser's own store keeps the whole form.

1. **The shorthand layer store cut the tail.** `background_layer()` (the
   style attribute's table path, `src/js/DomStyleBindings.cpp`) kept the
   first two words of a layer's position: `background: none left 10px top
   20px, none` stored `left 10px` and lost `top 20px` — in the declared
   `background` read and, through it, in the computed one.
2. **The computed reader mapped words one by one.** `resolved()`'s
   four-word branch answered each edge keyword its own percentage and each
   length its own text: `left 10px top 20px` computed `0% 10px 0% 20px`,
   four slots where the browser resolves two, because the percentage of an
   `<edge> <length>` pair depends on which side the length measures from
   (`right 10px` is `calc(100% - 10px)`, not `100% 10px`). The store-side
   branch truncated the same way for the same reason: a form it did not
   recognise fell through to the property's grammar, which keeps two-word
   entries, so `center left 10px` lost its centre word on the way to the
   store.
3. **The cascade table took the last colour it could find.** The
   `ShorthandKind::Background` expander (`expand()`'s fallback after the
   strict grammar refuses) scanned the parts for any `normalize_color()`
   word and kept the last one, so `background: red blue` stored a colour of
   `rgb(0, 0, 255)` where Chromium refuses the declaration whole; the loose
   scan is gone, and the strict grammar's refusal is the declaration's.
4. **A refusal poisoned the whole block.** A `background` the strict
   grammar refuses stayed in the block under its own name (the declaration
   list door and the attribute door refuse per declaration, as the browser
   does), but `declared_in` answered every longhand the shorthand covers
   `Found::Unknown` when the entry's text failed to expand — and the
   computed reads of the six list-valued longhands answer `''` for unknown,
   where the browser answers the initial value (`0% 0%`, `none`, `repeat`,
   `auto`, `scroll`, `padding-box`, `border-box`). A shorthand the table
   knows whose text does not expand and holds no `var()` is now a
   declaration that declares nothing, not an unknown one.

The four-word *computed* resolver itself already existed for `mask-position`
(a near edge keeps its length, a far one is `calc(100% - <length>)`, and the
mask suite pinned it) — the phase's work was mostly pointing
`background-position` at the same walk, and teaching it the percents as
arithmetic (`right 10%` is `90%`), which mask had kept as a calc.

## What measured it

The probe pages of Phase 1556, read beside Chromium 158.0.8127.0 through
`tools/watch/chrome.sh`: the four-value forms against the longhand, the
shorthand layer store, the single axes, `mask-position`, and the two refused
`background`s — each with the engine answering one or more of the four
defects before the mends, and agreeing with the browser after.
