// Phase 670, finding 670: a stroked path outside the canvas casts its offset
// shadow back inside, through the rasteriser's off-canvas coverage.
//
// The scan-line rasteriser clamped its rows and its spans to the canvas, so a
// stroke drawn past the edge contributed no captured pixels and no shadow. Its
// rows now reach the geometry's own extent (clipped to the shadow-relevant
// region) and its spans accumulate the coverage that falls outside the bitmap,
// which is flushed into the capture as the blur's source.
TEST(canvas_shadow_stroke_outside_casts_back_inside) {
    TestPage page;
    JsInterpreter& js = page.js;

    // A 6x6 square stroked at (-6,-6) with lineWidth 2: its edges sit at
    // x,y = -6 and 0, centred, so the stroke spans four pixels either side and
    // only the x,y = 0 edges touch the canvas. The offset of (8,8) lands the
    // shadow of the outside edges well inside. No blur, so each shadow pixel
    // answers for one stroke pixel.
    js.eval("var c = document.createElement('canvas'); c.width = 32; c.height = 32;"
            "var ctx = c.getContext('2d');"
            "function alphaAt(x,y) { var d = ctx.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4+3]; }"
            "function redAt(x,y) { var d = ctx.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4]; }");
    js.eval("ctx.shadowColor = '#000000'; ctx.shadowOffsetX = 8; ctx.shadowOffsetY = 8;"
            "ctx.lineWidth = 2; ctx.strokeStyle = '#ffffff';"
            "ctx.strokeRect(-6,-6,6,6);");

    // Shadow of the left edge (source x = -6) and of the top edge
    // (source y = -6), both fully off-canvas before Phase 670.
    assert(js.eval("alphaAt(2,5)").to_string() == "255");
    assert(js.eval("redAt(2,5)").to_string() == "0");
    assert(js.eval("alphaAt(5,2)").to_string() == "255");
    // Shadow of the x = 0 edge's off-canvas half (source y = -6, x = 0).
    assert(js.eval("alphaAt(8,2)").to_string() == "255");
    // Inside the stroked square, off the stroke: no shadow lands here (its
    // source, four pixels up-left at (-4,-4), is not part of the stroke), and
    // the stroke does not paint it either.
    assert(js.eval("alphaAt(4,4)").to_string() == "0");
    // The stroke's own corner (0,0) — the one point of the path that sits on
    // the canvas, half a pixel inside each band — paints itself, over whatever
    // shadow is under it.
    assert(js.eval("alphaAt(0,0)").to_string() == "255");
    assert(js.eval("redAt(0,0)").to_string() == "255");
}
