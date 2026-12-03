// Phase 670, finding 670: the part of a shape that hangs off the canvas is
// still a shadow source.
//
// With the capture clipped to the bitmap, a square that straddled the edge
// cast the shadow of its *clipped* remainder: the shadow pixel fed by a
// source pixel at (32,32) — one past the edge of a 32x32 canvas — came out
// empty, because that source pixel was dropped before it was ever captured.
// The capture now keeps it, and the shadow is whole.
TEST(canvas_shadow_of_shape_hanging_off_the_edge) {
    TestPage page;
    JsInterpreter& js = page.js;

    // A 6x6 square at (30,30) hangs four pixels past each edge of the 32x32
    // canvas. The offset of (-4,-4) translates every shadow pixel four up and
    // left, so the shadow of the off-canvas corner (32,32) lands at (28,28),
    // well inside. No blur, so each shadow pixel answers for one source pixel.
    js.eval("var c = document.createElement('canvas'); c.width = 32; c.height = 32;"
            "var ctx = c.getContext('2d');"
            "function alphaAt(x,y) { var d = ctx.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4+3]; }"
            "function redAt(x,y) { var d = ctx.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4]; }");
    js.eval("ctx.shadowColor = '#000000'; ctx.shadowOffsetX = -4; ctx.shadowOffsetY = -4;"
            "ctx.fillStyle = '#ffffff'; ctx.fillRect(30,30,6,6);");

    // Shadow of the on-canvas source pixel (30,30).
    assert(js.eval("alphaAt(26,26)").to_string() == "255");
    // Shadow of the off-canvas source pixel (32,32) — empty before Phase 670.
    assert(js.eval("alphaAt(28,28)").to_string() == "255");
    assert(js.eval("redAt(28,28)").to_string() == "0");
    // Shadow of the off-canvas source pixel (33,33).
    assert(js.eval("alphaAt(29,29)").to_string() == "255");
    // Before the shadow's near corner: nothing.
    assert(js.eval("alphaAt(25,25)").to_string() == "0");
    // The shape itself paints over its shadow where they overlap.
    assert(js.eval("alphaAt(30,30)").to_string() == "255");
    assert(js.eval("redAt(30,30)").to_string() == "255");
}
