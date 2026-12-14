# A removed frame's retained document and elements lose their accessors

**Still open:** after removal of an iframe, a page that kept references to its
document and an element in that document sees the old objects' accessors
answer `undefined`. Chromium 158 keeps the objects usable: the document's
`defaultView` becomes `null`, `body` remains an element, and the child's
`ownerDocument` remains the old document. The retained wrappers here still
exist, but their realm has been shut down and the getter functions no longer
run. Do not assume repairing `getComputedStyle` alone repairs the old objects.

The independent probe `tests/dom/1111-windowless.html` and
`tests/dom/1111-windowless.js` prints the three `frame removed` questions:
Chromium answers `true` for each and both main `d6b9722` and #1111 answer
`false` for each. It holds a reference to both `contentDocument` and
`contentWindow` before removing the iframe. Other methods, listeners, nested
frames, navigation and retained references need their own measurement.

## Files

`src/js/DomBindings.cpp`, `src/js/DomWindowBindings.cpp`, realm lifetime and
node wrapper code.

## Described in

Phase 1111 ([phase](../phases/1111-windowless-computed-style.md)).
