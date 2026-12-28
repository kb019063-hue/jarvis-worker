# A block canvas is placed beside its predecessor

Phase 1117's preliminary gradient-factory screenshot exposed this on unchanged
main 04a9c9e. Two 120x40 canvases with `canvas { display:block }` are painted
side by side at x=0 and x=120, y=0, rather than at x=0, y=0 and y=40 as
Chromium 158 places them. New factory paint simply made the misplaced second
bitmap visible. This is layout, not gradient-factory behavior.

```html
<!doctype html><style>html,body{margin:0}canvas{display:block}</style>
<canvas id=a width=120 height=40></canvas><canvas id=b width=120 height=40></canvas>
<script>
for(var id of ['a','b']) {
  var x=document.getElementById(id).getContext('2d');
  x.fillStyle=id==='a'?'red':'blue';x.fillRect(0,0,120,40);
}
</script>
```

**Reported follow-up:** honor block placement for canvas replaced elements without
changing intrinsic dimensions, inline canvas layout or bitmap coordinates.
Use a two-binary actual-PNG/rectangle trial and existing replaced-element,
body-origin and canvas controls; do not patch factory code to offset its ink.
Phase 1117's factory witness uses one visible canvas to avoid confounding
interface and multi-element layout; no production workaround was added.

## Files

`src/layout/LayoutTree.cpp`, `src/layout/LayoutBox.cpp` (placement/classification
needs investigation; these are not a claim or a prescribed repair).

## Described in

[Phase 1117](../phases/1117-both-contexts-make-gradients.md), found while
building the separate HTML/offscreen prototype-factory pixel witness.

## Note

This is an open follow-up, not part of the gradient-factory repair. Check the
active replaced-element claim before taking it; the symptom may share its root.

**Done in Phase 1006, verified in Phase 1233**
([phase](../phases/1233-block-canvas-already-stacks.md),
[finding](../findings/1233-block-canvas-was-already-blockified.md)). The two
120×40 block canvases now stack at (0,0) and (0,40), matching Chromium, and
all 480,000 screenshot pixels agree. A canvas-specific suite pins the
rectangles, inline positioning and painted pixels. The inline replaced-element
line-height discrepancy measured by the control remains separate.
