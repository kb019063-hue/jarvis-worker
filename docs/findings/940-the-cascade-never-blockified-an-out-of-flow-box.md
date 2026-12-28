# The cascade never blockified an out-of-flow or floated box

**Finding 940.** CSS 2.1 §9.7: "If `position` has a value of `absolute`
or `fixed`: the computed value of `display` is blockified." §9.5.1 says
the same for `float`. CSS Display 3 §2.7 gives the table (`inline` →
`block`, `inline-block` → `block`, `inline-table` → `table`). The engine
had the words nowhere: `resolve_style` applied each declaration as it
came and returned, `ComputedStyle::is_block_level()` looked at the
`display` enum alone, and `computed_longhand` serialised whatever was
declared.

Three faults followed, all measured against Chromium 158 on 8 December
2026 (the row's page and `tools/watch/chrome.sh`):

1. **The box.** `<span style="position:absolute">` with a block child
   stayed `Display::Inline`, so `build_boxes` made it an `InlineNode`
   and `split_inline_box_around_blocks` took it apart around the child:
   `--dump-layout` had no `#s1` at all, `getBoundingClientRect` read the
   split-out inner block's `80×10` at `(0,0)` with none of the span's
   padding or border, and the span's §10.3.7 width and position never
   ran. Chromium: `display=block`, content box `(8,8,80,10)`. A floated
   span had no box of any kind (`0,0,0,0` against Chromium's
   `0,140,*,36`).

2. **The answer.** `getComputedStyle(el).display` read the declaration:
   `inline` for the absolute span, `inline-block` for the
   `display:inline-block` one — Chromium answers `block` for both, and
   `block` for the floated span.

3. **The line.** Once the box *was* blockified (Phase 940's fix),
   counting it as a block child of its paragraph would wrap each side of
   it into its own anonymous block: `abcd … efgh` broke in two where
   Chromium keeps one line (`efgh` at `y=0 x=44`). `normalize_block_children`
   had to learn that an out-of-flow box is not part of the flow — the
   same skip `establishes_ifc` already had — and the paint walk had to
   learn that an inline formatting context's out-of-flow children are in
   no line and still take steps 2/8/9 (a modal `<dialog>` that was a
   direct child of a box with lines was never painted at all: suite 517
   failed on its one-pixel stroke the moment the body laid out its own
   lines).

The fix is in the cascade (a post-pass in `resolve_style`, after every
declaration has been seen, since `position` may follow `display` or
precede it) and in the read path (`computed_longhand` applies the same
table to the serialised answer), with the normalizer and paint changes
above as the consequences. Documented in
`docs/phases/940-out-of-flow-inline-boxes-are-blockified.md`; the suite
is `tests/suites/940-out-of-flow-inline-boxes-are-blockified.cpp`, and
with both halves of the fix mutated out it fails at its first computed
assertion.
