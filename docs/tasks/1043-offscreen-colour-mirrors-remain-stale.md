# Offscreen restore leaves stale colour, width and composite mirrors

Found by Phase 1043's independent restore trial on unchanged main `d71ee55d`.
Offscreen native drawing state restores, but ordinary colour, `lineWidth`
and `globalCompositeOperation` own mirrors still answer intervening values.
Phase 1043 repairs only restored gradient/pattern object identities. A first
wider mirror synchronizer lost three browser-correct main answers when saved
native fields had been corrupted by older invalid-setter bugs. It was
rejected, not shipped as a general state repair.

```js
var x=new OffscreenCanvas(8,8).getContext('2d');
x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.restore();
console.log(x.fillStyle); // browser #ff0000; here #00ff00
```

**Still open:** synchronize ordinary state readback without reentering native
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
