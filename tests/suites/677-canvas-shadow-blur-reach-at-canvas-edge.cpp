// Phase 670, finding 670: bounding-box blur buffers blur exactly what the
// canvas-sized ones did.
//
// The rewrite replaced the canvas-sized blur plane with one sized to the
// capture's bounding box expanded by the blur's reach. A source at the very
// edge of the canvas is where the two could disagree — the padded box is
// smallest there, so this pins the Gaussian impulse values of Phase 557 with
// the square in two corners.
TEST(canvas_shadow_blur_unchanged_at_canvas_edge) {
    TestPage page;
    JsInterpreter& js = page.js;

    // Top-left corner: shadowBlur 2 is sigma 1, and a one-pixel source gives
    // the Phase 557 impulse — 41 at the centre, 25 axially, 15 diagonally, 5
    // two pixels away — with the offset of (4,4) keeping every sample off the
    // white source shape.
    js.eval("var c = document.createElement('canvas'); c.width = 24; c.height = 24;"
            "var ctx = c.getContext('2d');"
            "function alphaAt(x,y) { var d = ctx.getImageData(0,0,24,24).data;"
            "return d[(y*24+x)*4+3]; }");
    js.eval("ctx.shadowColor = '#000000'; ctx.shadowBlur = 2;"
            "ctx.shadowOffsetX = 4; ctx.shadowOffsetY = 4;"
            "ctx.fillStyle = '#ffffff'; ctx.fillRect(0,0,1,1);");
    assert(js.eval("alphaAt(4,4)").to_string() == "41");
    assert(js.eval("alphaAt(5,4)").to_string() == "25");
    assert(js.eval("alphaAt(5,5)").to_string() == "15");
    assert(js.eval("alphaAt(6,4)").to_string() == "5");
    assert(js.eval("alphaAt(0,0)").to_string() == "255");

    // Bottom-right corner, mirrored: the same impulse at (19,19).
    js.eval("var c2 = document.createElement('canvas'); c2.width = 24; c2.height = 24;"
            "var ctx2 = c2.getContext('2d');"
            "ctx2.shadowColor = '#000000'; ctx2.shadowBlur = 2;"
            "ctx2.shadowOffsetX = -4; ctx2.shadowOffsetY = -4;"
            "ctx2.fillStyle = '#ffffff'; ctx2.fillRect(23,23,1,1);"
            "function alpha2At(x,y) { var d = ctx2.getImageData(0,0,24,24).data;"
            "return d[(y*24+x)*4+3]; }");
    assert(js.eval("alpha2At(19,19)").to_string() == "41");
    assert(js.eval("alpha2At(18,19)").to_string() == "25");
    assert(js.eval("alpha2At(18,18)").to_string() == "15");
    assert(js.eval("alpha2At(17,19)").to_string() == "5");
}
