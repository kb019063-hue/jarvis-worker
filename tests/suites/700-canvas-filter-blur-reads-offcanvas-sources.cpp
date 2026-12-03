// Phase 700, finding 700: a filter reads the primitive's off-canvas pixels.
//
// The filter input was the canvas-sized capture buffer, so a shape drawn
// outside the bitmap was invisible to `blur()` — the blur of the drawing "as a
// whole" blurred a shape the canvas had clipped away. The capture's off-canvas
// store (Phase 677) is the source; the blur then equals, pixel for pixel, the
// blur of the same shape drawn on-canvas and translated, because a Gaussian
// with transparent-outside padding cannot tell where the bitmap ends.
TEST(canvas_filter_blur_reads_offcanvas_sources) {
    TestPage page;
    JsInterpreter& js = page.js;

    // A: a 2x2 square fully off the left edge (x in [-2, 0)), blurred by 1px
    // (sigma 1, kernel radius 3). Its blur lands on the canvas at x = 0..2.
    js.eval("var ca = document.createElement('canvas'); ca.width = 20; ca.height = 16;"
            "var ctxA = ca.getContext('2d');"
            "ctxA.filter = 'blur(1px)'; ctxA.fillStyle = '#ffffff';"
            "ctxA.fillRect(-2, 7, 2, 2);"
            "function alphaA(x,y) { var d = ctxA.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");
    // C: the same square on-canvas, translated +7 (x in [5, 7)). Wherever both
    // answers exist they must agree: A at x, C at x+7.
    js.eval("var cc = document.createElement('canvas'); cc.width = 20; cc.height = 16;"
            "var ctxC = cc.getContext('2d');"
            "ctxC.filter = 'blur(1px)'; ctxC.fillStyle = '#ffffff';"
            "ctxC.fillRect(5, 7, 2, 2);"
            "function alphaC(x,y) { var d = ctxC.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");

    // Not a trivial pass: the translated blur really lands on the canvas.
    assert(js.eval("alphaA(0,7)").to_string() != "0");
    assert(js.eval("alphaA(1,7)").to_string() != "0");
    assert(js.eval("alphaA(0,8)").to_string() != "0");
    // And it is the same blur its on-canvas translation casts, row for row.
    assert(js.eval("alphaA(0,7)").to_string() == js.eval("alphaC(7,7)").to_string());
    assert(js.eval("alphaA(1,7)").to_string() == js.eval("alphaC(8,7)").to_string());
    assert(js.eval("alphaA(2,7)").to_string() == js.eval("alphaC(9,7)").to_string());
    assert(js.eval("alphaA(0,8)").to_string() == js.eval("alphaC(7,8)").to_string());
    assert(js.eval("alphaA(1,8)").to_string() == js.eval("alphaC(8,8)").to_string());
    // Beyond the kernel's reach of the source: nothing.
    assert(js.eval("alphaA(10,7)").to_string() == "0");
}
