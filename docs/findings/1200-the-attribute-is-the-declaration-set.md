# Finding 1200 — the attribute is the declaration set

**Status: fixed.** Where a `mask`'s text does not read back into the two
longhands it stands for, the inline writer still writes the shorthand and,
after it, the longhand that differs: `mask: none, none; mask-image: none;`
reads back into the same two longhands and the mark, and a copy made from the
attribute reads `mask` as Chromium 158 does.

**Severity:** a page that reads its own style attribute — a copy, an
`importNode`, a clone of a cloned element — lost the knowledge that a `mask`
had been written at all. Chromium 158 keeps it: `cloneNode(false).style.mask` is
`none, none` there and was `""` here. It was the one loss Phase 1100 recorded
of its own, filed as
[`docs/tasks/1125-a-copy-made-from-the-attribute-forgets-that-mask-was-written.md`](../tasks/1125-a-copy-made-from-the-attribute-forgets-that-mask-was-written.md)
and carried there by the landing session of 15 December 2026.

**Found by:** the trial of Phase 1100, whose two lost lines were counted and
named in the note of 15 December in #1100. The row was filed as task 1125.

**What changed:** `serialize_inline` (the inline writer of
`StyleState::text`, `src/js/DomStyleBindings.cpp`). Its `for_text` form answers
the empty string when a shorthand's text would not read back into the same
longhands, and the writer skipped the shorthand. The inline writer now, for
`mask` alone and only there, composes the shorthand's text, writes it, expands
it and writes after it each longhand whose value differs from the composed
text — and marks the longhands that agree as emitted, so they are not written
twice. The composed text and the longhand read back into the same two
longhands, and the mark is kept. `store()` writes the attribute from that text
unchanged, and `cloneNode` copies the attribute verbatim.

The reason is that a rule's text is a declaration list and the attribute *is*
the declaration set: a rule may drop a longhand its cascade still holds, and
Chromium's `cssText` does (`#r1 { mask: none, none; }`), but the attribute may
not, because re-parsing it is the whole content.

**Measured:** against Chromium 158.0.0 (`build/reference`) on 18 December
2026, beside `main`'s binary of `e310ba6`, with
`tools/watch/try.sh /tmp/pr2/m1125`: 80 lines, 21 differ on `main` and 17 with
the change — **mended 4, LOST 0**; the four are the page's `clone =>` lines.
The task's shape (`mask: none, none` then `maskImage: none`) now writes
`mask: none, none; mask-image: none;`, and a copy computes
`mask-image: none`, `mask-repeat: repeat`, `style.length` 2. A suite of 1200,
`tests/suites/1200-a-copy-made-from-the-attribute-reads-mask.cpp`, holds the
attribute, the copy, the `-webkit-mask` name, the rule's text and the cascade;
the suite is red on `main`. `make -j2 test` is 1075 suites green, and the
style-side differentials (`diff-style-api`, `diff-declarations`, `diff-rules`,
`diff-computed`, `diff-values`, `diff-selectors`) are all 0 disagreements.

**What is still open:** the rest of `mask`'s longhands — position, size,
origin, clip, composite, mode and the eight `mask-border-*` — are still not
properties here, so a layer's text still does not have them
([task 1100](../tasks/1100-the-rest-of-masks-longhands.md)). The rule's text
is now the shorthand and the longhand that differs (`#r1 { mask: none, none;
mask-image: none; }`), where Chromium 158 keeps only the shorthand: the
attribute's need is met and the rule's text is a little longer than the
browser's. Painting of a mask is separate again.

The phase is
[`docs/phases/1200-a-copy-made-from-the-attribute-reads-mask.md`](../phases/1200-a-copy-made-from-the-attribute-reads-mask.md).
