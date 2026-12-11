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

**Still open:** repair the HTML binding without changing restored native
paint, invoking author setters, or erasing author shadows. Preserve empty
stack semantics, nested stacks, explicit deletions, reset/resize boundaries,
GC/lifetime, gradients and patterns. Phase 1043 fixes the separate offscreen
path; its reference fixture keeps these HTML differences visible. Do not
assume its offscreen mirror strategy must be copied without a wider trial.

## Files

`src/js/DomHtmlBindings.cpp`, `tests/canvas/1043-restored-paint.js` (reference
questions; add a new phase's own suite and fixture).

## Described in

[Phase 1043](../phases/1043-offscreen-restores-its-paint.md),
[finding 1043](../findings/1043-offscreen-paint-mirrors-were-not-restored.md).
HTML Canvas 2D drawing-state stack and Web IDL property shadowing.

## Note

Run `python3 tests/canvas/check_1043.py --main MAIN --candidate CANDIDATE`.
The HTML alpha and shadow questions are deliberately not changed to match
main. Compare browser/main/candidate script answers and actual pixels with
zero LOST, including states main gets right only by coincidence.
