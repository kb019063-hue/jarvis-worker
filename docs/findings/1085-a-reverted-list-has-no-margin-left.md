# Finding 1085 — a reverted list has no margin-left, and a plain list is not indented in layout

Two things were measured beside the change of Phase 1085.

**Read back.** `all: revert` answered `margin-left: 40px` for `ul`, `ol` and `dl`
(the reader's fallback table), where the browser has the 40px of a list as its
`padding-left` and no margin, and none at all on a `dl`. The fallback now answers a
blockquote only; the rest agree with Chromium 158 and jsdom 31.

**Laid out.** A `li` inside a plain `ul` starts at 8px in the engine and at 48px in
Chromium (the body's 8px plus the list's 40px padding). The reverted list is the
same, so Phase 1085 changes no layout. The list indent is a layout gap of its own;
it is not a row yet and is recorded here for one.
