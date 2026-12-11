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

**Still open:** HTML `save`/`restore` remain bound to their construction owner
for foreign receivers. Calls with foreign receivers or authored prototype
state properties deliberately delegate to the original wrapper and can still
rewrite translucent paint or remove author shadows. Repair these together
with context interface/live-property semantics, not by throwing alone: a
wider Phase 1054 cut lost two prototype/invalid-receiver answers main got
right by coincidence. The committed prototype and receiver controls must
lose nothing. General colour readback/setter validation, wide-gamut
serialization and reset/resize preservation of explicit own author shadows
also remain open. This row is not finished.

## Files

`src/js/DomHtmlBindings.cpp`, `tests/canvas/1043-restored-paint.js` (reference
questions), `tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp`,
`tests/canvas/1054-{html-restore,html-receivers,prototype-controls}.{html,js}`.

## Described in

[Phase 1043](../phases/1043-offscreen-restores-its-paint.md),
[finding 1043](../findings/1043-offscreen-paint-mirrors-were-not-restored.md).
HTML Canvas 2D drawing-state stack and Web IDL property shadowing.

## Note

Run `python3 tests/canvas/check_1043.py --main MAIN --candidate CANDIDATE`.
Also run `tests/canvas/check_1054.py` with the same binary arguments.
The HTML alpha and shadow questions are deliberately not changed to match
main. Compare browser/main/candidate script answers and actual pixels with
zero LOST, including states main gets right only by coincidence.
