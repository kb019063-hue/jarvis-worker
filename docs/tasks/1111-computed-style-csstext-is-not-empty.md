# A computed declaration's cssText serializes its block instead of being empty

**Before Phase 1128:** Chromium 158 and jsdom 31 return the empty string for
`getComputedStyle(element).cssText`, even when the element is connected and
styled. Here it serializes the computed block. The same mismatch appears on a
styled `::before` pseudo-element. This is not the inline `element.style` or a
rule's writable declaration, whose `cssText` must keep serializing its block.

`tests/dom/1111-windowless.html` and `tests/dom/1111-windowless.js` show six
connected-element examples. On main `d6b9722` and #1111 the page's first is
`"display: block; unicode-bidi: isolate; margin-left: 13px; color: rgb(1, 2, 3);"`,
while Chromium and jsdom each answer `""`. Ask empty and live declarations,
mutation and pseudo-elements against both references before a mend.

## Files

`src/js/DomStyleBindings.cpp`, `tests/suites/`.

## Described in

Phase 1111 ([phase](../phases/1111-windowless-computed-style.md)).

## Done in Phase 1128

For a computed declaration whose accessor's realm is live, `cssText` now
answers the empty string without clearing or changing any computed values.
Inline styles and rule declarations still serialize their blocks. See
[phase 1128](../phases/1128-computed-csstext.md) and
[finding 1128](../findings/1128-computed-csstext.md).

A declaration made by a frame's own realm still answers `undefined` through
its original getter after that frame is removed: the realm has been shut down
and its getter no longer runs. That lifetime defect is already tracked in
[the removed-frame task](1111-a-removed-frames-document-loses-its-accessors.md),
not as computed block serialization.
