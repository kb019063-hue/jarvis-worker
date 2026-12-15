# A computed declaration's cssText serializes its block instead of being empty

**Still open:** Chromium 158 and jsdom 31 return the empty string for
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
