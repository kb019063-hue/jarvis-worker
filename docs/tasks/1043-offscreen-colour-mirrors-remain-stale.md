# Offscreen restore leaves stale colour, width and composite mirrors

Found by Phase 1043's independent restore trial on unchanged main `d71ee55d`.
Offscreen native drawing state restored, but ordinary colour, `lineWidth` and
`globalCompositeOperation` own mirrors answered with intervening values. Phase
1043 first repaired restored gradient/pattern object identities. A wider mirror
synchronizer then lost three browser-correct answers when invalid setters had
corrupted saved native fields; that synchronizer was rejected rather than
shipped as a general state repair.

```js
var x=new OffscreenCanvas(8,8).getContext('2d');
x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.restore();
console.log(x.fillStyle); // browser #ff0000; here #00ff00
```

**Phase 1209:** ordinary legacy-sRGB colours, numeric widths and composite
operations are mirrored across Offscreen save/restore without setter reentry,
loss of alpha, or replacement of author shadows ([phase](../phases/1209-offscreen-state-mirrors.md),
[finding](../findings/1209-offscreen-mirror-frames.md)). Saved invalid or
unsupported values retain the old path rather than copying a corrupted native
field.

**Phase 1246:** invalid native setters are ignored instead of corrupting
renderer state ([phase](../phases/1246-an-invalid-canvas-assignment-is-ignored.md),
[finding](../findings/1246-an-invalid-assignment-corrupted-the-drawing-state.md)).

**Phase 1287:** Offscreen `save()` records a numeric width for primitive strings
and booleans when ECMAScript numeric conversion agrees with the native width;
`restore()` restores that mirror ([phase](../phases/1287-offscreen-restores-converted-widths.md),
[finding](../findings/1287-converted-widths-were-not-saved.md)).

**Phase 1319 — direct `lineWidth` assignment readback:** HTML and Offscreen
2D contexts now apply ECMAScript ToNumber once, including object conversion
side effects and exceptions; invalid, nonfinite and nonpositive values leave
the native width and mirror unchanged. An accepted value is narrowed to the
renderer float and read back as that number. An explicit own `lineWidth`
author shadow continues through ordinary property assignment, and Offscreen
save/restore retains the accepted width ([phase](../phases/1319-canvas-linewidth-uses-ecmascript-tonumber.md),
[finding](../findings/1319-direct-linewidth-assignment-kept-an-unconverted-mirror.md)).

**Still open:** wide-gamut paint and `currentColor` serialization, plus broader
Canvas interface, property-shape and prototype semantics. Those are outside the
direct-width assignment slice.

## Files

`ROADMAP.md`, `include/litebird/js/Heap.hpp`, `src/js/JsValue.cpp`,
`src/js/DomHtmlBindings.cpp`, `docs/phases/1319-canvas-linewidth-uses-ecmascript-tonumber.md`,
`docs/findings/1319-direct-linewidth-assignment-kept-an-unconverted-mirror.md`,
`tests/suites/1319-canvas-linewidth-conversion.cpp`,
`tests/canvas/1319-offscreen-linewidth-conversion.html` and
`tests/canvas/1319-offscreen-linewidth-conversion.js`.

## Described in

[Phase 1043](../phases/1043-offscreen-restores-its-paint.md) and
[finding 1043](../findings/1043-offscreen-paint-mirrors-were-not-restored.md);
[Phase 1209](../phases/1209-offscreen-state-mirrors.md) and
[finding 1209](../findings/1209-offscreen-mirror-frames.md);
[Phase 1246](../phases/1246-an-invalid-canvas-assignment-is-ignored.md) and
[finding 1246](../findings/1246-an-invalid-assignment-corrupted-the-drawing-state.md);
[Phase 1287](../phases/1287-offscreen-restores-converted-widths.md) and
[finding 1287](../findings/1287-converted-widths-were-not-saved.md);
[Phase 1319](../phases/1319-canvas-linewidth-uses-ecmascript-tonumber.md) and
[finding 1319](../findings/1319-direct-linewidth-assignment-kept-an-unconverted-mirror.md).

## Note

`tests/canvas/1043-restored-paint.js` retains the restore and right-by-coincidence
controls. The Phase 1319 suite and Chromium comparison cover direct conversion,
object effects and exceptions, invalid assignments, author shadows, renderer
precision, and save/restore.
