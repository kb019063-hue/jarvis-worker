# An offscreen context reads the wrong paint after restore

Found by Phase 1037's independent CanvasGradient trial, on unchanged main
`ac71d0ad` and with its interface-only change. A saved gradient restored on
an offscreen 2D context still reads as the colour assigned inside the save:

```js
var c=new OffscreenCanvas(8,8), x=c.getContext('2d');
var g=x.createLinearGradient(0,0,8,0);
g.addColorStop(0,'red');g.addColorStop(1,'blue');
x.fillStyle=g;x.strokeStyle=g;x.save();
x.fillStyle='white';x.strokeStyle='black';x.restore();
console.log(x.fillStyle===g && x.strokeStyle===g); // browser true; here false
```

All three gradient factories reproduce it. HTML contexts already install
`install_canvas_save_restore`, which drops own colour slots when restoring
native paints; offscreen contexts do not. This is older than the gradient
interface. Phase 1037 leaves it visibly red in its independent PNG cell19 and
reports all three script answers, requiring exact main parity. Its 48 raw
interpolated-pixel questions stay unchanged: native painting restores the
gradient despite the stale property read. Both HTML and offscreen pixels
show the older pixel-centre/interpolation gap, not a new restore-paint loss.

Done is: both style reads preserve the saved object and subsequent fills and
strokes use that paint, for gradients and patterns, in HTML and offscreen
contexts; colour resets and save-stack semantics still work. Use a native
suite and browser/main/candidate answers and actual pixel comparisons with
zero LOST. Likely files: `src/js/DomHtmlBindings.cpp`, with no rasterizer
change needed. See [Phase 1037](../phases/1037-canvas-gradients-have-their-interface.md).
