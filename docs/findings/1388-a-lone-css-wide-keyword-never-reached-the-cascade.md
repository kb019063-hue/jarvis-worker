# Finding 1388 — a lone CSS-wide keyword never reached the cascade

Phase 1344 measured the row on three probe pages, each a parent and one
child: `margin: inherit` under a parent with `margin: 11px`, `border-width:
inherit` under a parent with `7px`, `border-color: inherit` under a red
ring. On every page `getComputedStyle` agreed with Chromium 158.0.0 — the
style object resolves a lone CSS-wide keyword where it normalises the
declaration — and the paint differed, 440, 12,334 and 1,000 pixels then.
The read and the paint read two different stores: the object model answers
the keyword, the sheet's cascade applies the raw text.

The mechanism: `expand_shorthand` splits a shorthand into per-longhand
declarations, and `apply_longhand` parses each one. A length parser does
not know `inherit`, a colour parser does not know it either, and a parse
failure stores the initial value — so the longhand took the initial while
the browser copies the parent's used value (CSS Cascade 5 §2). The margin,
padding and inset shorthands already split a lone keyword into per-side
longhands carrying it, so the drop lived in `apply_longhand` for all of
them; the `border` shorthand read the bare keyword as a width token and
needed its own split.

The fix is one law asked once: the declaration is the keyword, so the
property takes the keyword's cascade meaning **before** the property chain
reads the text. The gate at the top of `apply_longhand` answers `inherit`
from the parent's computed style (`m_inherit_parent`, live for the length
of the cascade) and `initial`/`unset` from the initial one — the margin,
padding and inset families per physical side (the logical spellings mapped
through `logical_physical_side`, the `auto`/set flags and the deferred
`calc()` slots with them), the border width, style and colour families per
edge, the colour's `currentcolor` bit with them (finding 1302's store, the
initial colour resolving in the same final pass an explicit `currentcolor`
does). `revert` and `revert-layer` stay with the parsers, as before.

The probe pages, re-measured as pixels with the finding's harness against
`build/reference`, said what the store still held beside the keyword: the
paint drew a ring for a width with `border-style` none, and layout
reserved it, where the browser collapses the used width to zero under a
style that draws nothing (CSS 2.1 §8.5.3) — the engine's stored width is
the *used* width, 0 until a declaration or a keyword answer sets it. The
mend is `used_border` at every consumer (layout dimensions, the intrinsic
spacings, the collapsed winner, the two paint sites), and the keyword
gate's `initial` answers the mapping's own `medium`, 3px. `box_sizing_and_constraints`
had the old reservation-without-style numbers; the browser lays that page
at 230/170 and the suite holds the browser's now.

Numbers, all against Chromium 158.0.0 at 800x600 on 23 December 2026: the
three probe pages **220 / 1,407 / 1,036 differing pixels before the
change, 0 / 0 / 0 after**; the fifteen-line wide trial page (the keyword
family across the shorthands, the longhands, the logical spellings and the
`border` shorthand's keyword) **main 9 lines off the browser, the pull
request mends 7 and loses 0**; the computed reads agreed on every door
before and after, which is why the read could not find the defect. Pinned
by `tests/suites/1388-a-lone-css-wide-keyword-answers-the-cascade.cpp`
(twenty-six exact pixels, each read off the browser's screenshot) and the
reftest `border_lone_css_wide_keyword_reaches_the_cascade` (twenty-three
assertions); 1,213/1,213 engine suites and 91/91 reftest pages green.

Two neighbours measured beside it, both with evidence on `main` and both
left as rows: the user-agent sheet's `body { color: #222222 }` paints
every currentcolour ring `#222222` where the browser paints black (`main`
draws it on a plain `border-width: 7px; border-style: solid` page, no
keyword anywhere, `--dump-paint` names the colour, while `getComputedStyle`
answers `rgb(0, 0, 0)`); and the stored-width convention itself — a
`border-width: inherit` under a parent with no border takes the parent's
used 0 here and the browser's computed `medium` there, and the engine's
inline-band machinery and its 1,213 green suites hold the used-width
store. A computed-medium shift is a store-wide row, not a keyword's.
