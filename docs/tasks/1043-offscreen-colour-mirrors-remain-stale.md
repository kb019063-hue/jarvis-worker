# Offscreen restore leaves stale colour, width and composite mirrors

Found by Phase 1043's independent restore trial on unchanged main `d71ee55d`.
Offscreen native drawing state restored, but ordinary colour, `lineWidth`
and `globalCompositeOperation` own mirrors answered intervening values.
Phase 1043 repairs only restored gradient/pattern object identities. A first
wider mirror synchronizer lost three browser-correct main answers when saved
native fields had been corrupted by older invalid-setter bugs. It was
rejected, not shipped as a general state repair.

```js
var x=new OffscreenCanvas(8,8).getContext('2d');
x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.restore();
console.log(x.fillStyle); // browser #ff0000; here #00ff00
```

**Scope after Phase 1043:** synchronize ordinary state readback without reentering native
setters, destroying alpha or author shadows, or losing coincidentally correct
answers after invalid assignments. In particular, invalid style strings,
nonpositive widths and unknown composite operations currently corrupt native
fields; a blanket synchronizer makes their restored property answers worse.
Do not fix general setters casually in the object-identity task.

## Files

`src/js/DomHtmlBindings.cpp`, `src/js/JsValue.cpp` (setter behavior if needed).

## Described in

[Phase 1043](../phases/1043-offscreen-restores-its-paint.md),
[finding 1043](../findings/1043-offscreen-paint-mirrors-were-not-restored.md).

## Note

`tests/canvas/1043-restored-paint.js` retains a saved/inner colour cross-product
and all three right-by-coincidence controls. Keep zero LOST against Chromium
and main, with real native pixel and explicit own-property controls too.

**Phase 1209:** valid ordinary legacy-sRGB colour, numeric width and composite
mirrors are restored without calling setters or replacing author-defined own
properties ([phase](../phases/1209-offscreen-state-mirrors.md),
[finding](../findings/1209-offscreen-mirror-frames.md)). Independent browser
comparisons include the original correct-by-coincidence controls. Still open:
invalid native setters; width values accepted after numeric conversion;
wide-gamut and `currentColor` serialization; and the interface/property-shape
and prototype controls. A saved invalid or unsupported value deliberately
keeps the pre-1209 path rather than copying its corrupted native state.

**Phase 1246 — the invalid native setters, mended**
([phase](../phases/1246-an-invalid-canvas-assignment-is-ignored.md),
[finding](../findings/1246-an-invalid-assignment-corrupted-the-drawing-state.md)):
an assignment the attribute does not take no longer reaches the renderer.
`fillStyle` and `strokeStyle` ask `CssColor::parse` whether the string is a
colour (it used to be `Color::parse`, which answers black for anything),
`lineWidth` takes only a finite number greater than zero, and
`globalCompositeOperation` only one of the §4.12.5.1.10 modes — an unknown name
used to be stored, and the compositor then painted `source-over` under it. The
assignment returns handled and unchanged, so the object's own mirror is not
written either, and the drawing state a `save()` copies is one the browser
could have had. The pre-1209 path for saved invalid values is now reached only
by a value that was valid when it was assigned.

**Phase 1287:** `save()` records a numeric width for a primitive string or
boolean when Web IDL's conversion agrees with the native value; `restore()`
then restores that mirror ([phase](../phases/1287-offscreen-restores-converted-widths.md),
[finding](../findings/1287-converted-widths-were-not-saved.md)).

**Still open:** direct `lineWidth` readback after conversion, object numeric
conversion, and the legacy setter's invalid-string grammar (for example,
`'3px'` is accepted here); wide-gamut and `currentColor` serialization
(`x.fillStyle = 'currentColor'` reads back the text where the browser writes
`#000000`); and the interface/property-shape and prototype controls.
