// Phase 700, finding 700: a filter sees the part of a shape that hangs off the
// canvas, not just its clipped remainder.
//
// A square straddling the left edge blurs differently from the same square
// clipped to the bitmap: the blur of the whole drawing pulls weight from the
// off-canvas half. The first cut of this phase blurred the clipped remainder
// (the canvas-sized capture buffer), so the straddling square's blur equalled
// the blur of its on-canvas part alone — which is what this suite refuses.
TEST(canvas_filter_blur_sees_the_offcanvas_half_of_a_straddling_shape) {
    TestPage page;
    JsInterpreter& js = page.js;

    // A: a 6x2 square straddling the left edge (x in [-2, 4)), blurred by 1px.
    js.eval("var ca = document.createElement('canvas'); ca.width = 20; ca.height = 16;"
            "var ctxA = ca.getContext('2d');"
            "ctxA.filter = 'blur(1px)'; ctxA.fillStyle = '#ffffff';"
            "ctxA.fillRect(-2, 7, 6, 2);"
            "function alphaA(x,y) { var d = ctxA.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");
    // B: the clipped world — only the on-canvas half (x in [0, 4)), same blur.
    // The filter must not answer this: the source is the whole square.
    js.eval("var cb = document.createElement('canvas'); cb.width = 20; cb.height = 16;"
            "var ctxB = cb.getContext('2d');"
            "ctxB.filter = 'blur(1px)'; ctxB.fillStyle = '#ffffff';"
            "ctxB.fillRect(0, 7, 4, 2);"
            "function alphaB(x,y) { var d = ctxB.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");
    // C: the whole square translated +7 fully on-canvas (x in [5, 11)), which
    // is what A's blur must equal on the strip both can see.
    js.eval("var cc = document.createElement('canvas'); cc.width = 20; cc.height = 16;"
            "var ctxC = cc.getContext('2d');"
            "ctxC.filter = 'blur(1px)'; ctxC.fillStyle = '#ffffff';"
            "ctxC.fillRect(5, 7, 6, 2);"
            "function alphaC(x,y) { var d = ctxC.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");

    // The clipped world is visibly different from the whole-shape blur at the
    // edge: pre-Phase 700 these two were equal, which is the failure.
    assert(js.eval("alphaA(0,7)").to_string() != js.eval("alphaB(0,7)").to_string());
    // And A equals its translated whole-shape twin where both are on-canvas.
    assert(js.eval("alphaA(0,7)").to_string() == js.eval("alphaC(7,7)").to_string());
    assert(js.eval("alphaA(1,7)").to_string() == js.eval("alphaC(8,7)").to_string());
    assert(js.eval("alphaA(2,7)").to_string() == js.eval("alphaC(9,7)").to_string());
    assert(js.eval("alphaA(3,8)").to_string() == js.eval("alphaC(10,8)").to_string());
}
