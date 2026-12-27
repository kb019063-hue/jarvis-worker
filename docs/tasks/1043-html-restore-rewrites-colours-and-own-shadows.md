# HTML canvas restore rewrites translucent colours and author-defined shadows

Found by Phase 1043's independent browser/main/candidate trial while repairing
offscreen paint readback. This is present on unchanged main `d71ee55d`.
The HTML context's binding synchronizer calls `set_property` with `to_hex()`
after every restore, even an empty one. That changes a restored translucent
native paint to an opaque colour. It also removes explicit author-defined
own style properties when the native saved paint is a gradient or pattern.

```js
var x=document.createElement('canvas').getContext('2d');
x.fillStyle='rgba(255, 0, 0, 0.5)';
x.restore(); // empty native stack: should do nothing
x.fillRect(0,0,8,8);
console.log(x.getImageData(2,2,1,1).data[3]); // browser 128; here 255
```

A second reproduction sets `fillStyle` to a gradient, saves, defines an own
`fillStyle` data property with value `'author'`, then restores. The browser
still answers `'author'`; the HTML synchronizer erases the property. Own
accessors and nonconfigurable own data properties reproduce this too.

**Ordinary-owner restore repaired in Phase 1054**
([phase](../phases/1054-html-restore-keeps-paint-and-shadows.md),
[finding](../findings/1054-html-restore-reentered-paint-setters.md)). It writes
only engine-owned mirror cells, does not reenter setters or mutate native
paint, and preserves explicit own author definitions/deletions. Translucent
fill/stroke, three gradient factories, patterns, empty/nested/capped native
stacks, reset/resize stack clearing and saved-paint GC retention are covered.
The offscreen path is unchanged.

**Phase 1454 repaired the receiver and live-property path**
([phase](../phases/1454-html-restore-uses-receiver.md),
[finding](../findings/1454-html-restore-captured-owner.md)). HTML
`save`/`restore` and the four state attributes now use shared prototype
members and validate the actual receiver. Hidden readback slots are refreshed
from native state without reentering script setters or capturing the
construction owner. Own and authored prototype data properties/accessors keep
ordinary JavaScript behavior. The new shadow-edge control matches Chromium on
103/103 answers with zero LOST; the canonical Phase 1054 comparison has zero
LOST on scripts and pixels.

**Still open:** general colour readback/setter validation, named-colour and
alpha-precision serialization, wide-gamut/OKLCH forms, remaining own-key and
seal/freeze/prevent predicate differences, and other context interface members
remain open. The offscreen path is unchanged. This row is not finished.

## Files

`src/js/DomHtmlBindings.cpp`, `src/js/JsValue.cpp`,
`include/litebird/js/DomBindings.hpp`, `include/litebird/js/JsValue.hpp`,
`tests/canvas/1043-restored-paint.js` (reference questions),
`tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp`,
`tests/suites/1454-html-restore-uses-receiver.cpp`,
`tests/canvas/1054-{html-restore,html-receivers,prototype-controls}.{html,js}`,
`tests/canvas/1454-html-shadow-edges.{html,js}`, and
`tests/canvas/check_1054.py`.

## Described in

[Phase 1043](../phases/1043-offscreen-restores-its-paint.md),
[finding 1043](../findings/1043-offscreen-paint-mirrors-were-not-restored.md),
[Phase 1054](../phases/1054-html-restore-keeps-paint-and-shadows.md),
[finding 1054](../findings/1054-html-restore-reentered-paint-setters.md),
[Phase 1454](../phases/1454-html-restore-uses-receiver.md), and
[finding 1454](../findings/1454-html-restore-captured-owner.md).
HTML Canvas 2D drawing-state stack and Web IDL property shadowing.

## Note

Run `python3 tests/canvas/check_1043.py --main MAIN --candidate CANDIDATE`.
Also run `tests/canvas/check_1054.py` with the same binary arguments.
The HTML alpha and shadow questions are deliberately not changed to match
main. Compare browser/main/candidate script answers and actual pixels with
zero LOST, including states main gets right only by coincidence.
