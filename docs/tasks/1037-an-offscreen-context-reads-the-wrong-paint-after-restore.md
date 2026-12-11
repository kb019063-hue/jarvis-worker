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


## Resolved object-paint readback in Phase 1043

**Done for the saved gradient/pattern objects described above** in
[Phase 1043](../phases/1043-offscreen-restores-its-paint.md)
([finding 1043](../findings/1043-offscreen-paint-mirrors-were-not-restored.md)).
The offscreen binding keeps traced object-paint mirrors beside successful
native saves and updates only existing engine mirrors on restore. Native
pixels, colours, stack cap/empty pops, resize boundaries, author-defined
shadows, deleted slots and GC/worker lifetime are preserved. HTML object
paint controls stay green without modifying the HTML synchronizer.

**Remaining work is separate:** ordinary offscreen colour/width/composite
mirrors still have their pre-existing stale reads
([task](1043-offscreen-colour-mirrors-remain-stale.md)); the HTML helper's
alpha and author-shadow defects also remain
([task](1043-html-restore-rewrites-colours-and-own-shadows.md)). A wider
synchronizer was rejected after three LOST answers, rather than changing
general setters inside this object-identity repair. Canvas 2D completion,
factory conversions and interpolated-pixel differences remain open.

The landing receiver return was repaired before acceptance: both offscreen
methods check/use their actual receiver, not a captured construction context.
Borrowing across offscreen contexts works; invalid receivers throw without
changing either stack. Exact 385/169-line independent pages and the original
369-line/whole-PNG trial all have zero LOST on receiver-repair source.
