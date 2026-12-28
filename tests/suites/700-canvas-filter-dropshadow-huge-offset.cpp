// Phase 700, finding 700: `drop-shadow()` with a huge offset lands the shadow
// of a far-off source on the canvas — the filter twin of the Phase 677 case.
//
// `drop-shadow(dx, dy)` reads its source at (x - dx, y - dy), so a source a
// hundred thousand pixels away with an offset that cancels it paints exactly
// where the arithmetic says. The canvas-sized filter input saw nothing there.
// The offsets are the true ones, never clamped: the band of source pixels that
// can reach the canvas is canvas + 2 * reach wide wherever the offset puts it.
TEST(canvas_filter_dropshadow_huge_offset_lands_on_canvas) {
    TestPage page;
    JsInterpreter& js = page.js;

    // Sharp: the shadow of the far-off square lands at [100000 - 99990,
    // 100004 - 99990) = [10, 14), rows [3, 7), opaque red. The source itself
    // is entirely off-canvas, so the canvas shows the shadow and nothing else.
    js.eval("var ca = document.createElement('canvas'); ca.width = 20; ca.height = 16;"
            "var ctxA = ca.getContext('2d');"
            "ctxA.filter = 'drop-shadow(-99990px 0px red)';"
            "ctxA.fillStyle = '#ffffff'; ctxA.fillRect(100000, 3, 4, 4);"
            "function px(x,y) { var d = ctxA.getImageData(0,0,20,16).data;"
            "var i = (y*20+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; }"
            "function alphaA(x,y) { var d = ctxA.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");
    assert(js.eval("px(10,3)").to_string() == "255,0,0,255");
    assert(js.eval("px(13,6)").to_string() == "255,0,0,255");
    assert(js.eval("px(9,3)").to_string() == "0,0,0,0");
    assert(js.eval("px(14,3)").to_string() == "0,0,0,0");
    assert(js.eval("alphaA(12,2)").to_string() == "0");

    // Blurred by 2px (sigma 2, kernel radius 6): the landed shadow softens,
    // inside the reach and nothing beyond it.
    js.eval("var cb = document.createElement('canvas'); cb.width = 20; cb.height = 16;"
            "var ctxB = cb.getContext('2d');"
            "ctxB.filter = 'drop-shadow(-99990px 0px 2px red)';"
            "ctxB.fillStyle = '#ffffff'; ctxB.fillRect(100000, 3, 4, 4);"
            "function alphaB(x,y) { var d = ctxB.getImageData(0,0,20,16).data;"
            "return d[(y*20+x)*4+3]; }");
    assert(js.eval("parseInt(alphaB(12,4)) > 0").to_string() == "true");
    // Inside the landed shadow's rows, past the kernel's horizontal reach
    // (x < 4 receives nothing from a source at [100000, 100004) via an offset
    // of -99990 and a radius of 6), and one row past the vertical reach.
    assert(js.eval("alphaB(3,4)").to_string() == "0");
    assert(js.eval("alphaB(12,13)").to_string() == "0");

    // The same on an OffscreenCanvas, which shares this pipeline.
    js.eval("var oc = new OffscreenCanvas(20, 16);"
            "var octx = oc.getContext('2d');"
            "octx.filter = 'drop-shadow(-99990px 0px red)';"
            "octx.fillStyle = '#ffffff'; octx.fillRect(100000, 3, 4, 4);"
            "function opx(x,y) { var d = octx.getImageData(0,0,20,16).data;"
            "var i = (y*20+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; }");
    assert(js.eval("opx(10,3)").to_string() == "255,0,0,255");
    assert(js.eval("opx(14,3)").to_string() == "0,0,0,0");
}
