// Phase 670, finding 670: a shape outside the canvas casts its offset shadow
// back inside.
//
// The shadow capture kept only the primitive's pixels that landed on the
// bitmap; `set_pixel_safe` dropped everything past the edge at its bounds
// check. A shape wholly off-canvas therefore cast no shadow at all, even
// though its offset aims the shadow straight back at the canvas. The capture
// now keeps the off-canvas pixels beside the bitmap (Phase 670), so the
// shadow is painted from them.
TEST(canvas_shadow_cast_from_fully_offcanvas_shape) {
    TestPage page;
    JsInterpreter& js = page.js;

    // Top-left: the 4x4 square sits entirely above-left of the bitmap and its
    // offset of (8,8) lands the shadow at (0,0)-(4,4), inside. No blur: the
    // shadow is the shape's own coverage, translated.
    js.eval("var c = document.createElement('canvas'); c.width = 32; c.height = 32;"
            "var ctx = c.getContext('2d');"
            "function alphaAt(x,y) { var d = ctx.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4+3]; }"
            "function redAt(x,y) { var d = ctx.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4]; }");
    js.eval("ctx.shadowColor = '#000000'; ctx.shadowOffsetX = 8; ctx.shadowOffsetY = 8;"
            "ctx.fillStyle = '#ffffff'; ctx.fillRect(-8,-8,4,4);");

    // The shadow of an opaque black-shadowed white square: opaque black.
    assert(js.eval("alphaAt(0,0)").to_string() == "255");
    assert(js.eval("redAt(0,0)").to_string() == "0");
    assert(js.eval("alphaAt(3,3)").to_string() == "255");
    // One pixel past the shadow's far corner: nothing.
    assert(js.eval("alphaAt(4,4)").to_string() == "0");
    // And the shape itself never crossed the edge, so nothing else is drawn.
    assert(js.eval("alphaAt(10,10)").to_string() == "0");

    // Bottom-right: same, mirrored. The square sits past (32,32) and the
    // offset of (-8,-8) pulls its shadow back to (28,28)-(32,32).
    js.eval("var c2 = document.createElement('canvas'); c2.width = 32; c2.height = 32;"
            "var ctx2 = c2.getContext('2d');"
            "ctx2.shadowColor = '#000000'; ctx2.shadowOffsetX = -8; ctx2.shadowOffsetY = -8;"
            "ctx2.fillStyle = '#ffffff'; ctx2.fillRect(36,36,4,4);"
            "function alpha2At(x,y) { var d = ctx2.getImageData(0,0,32,32).data;"
            "return d[(y*32+x)*4+3]; }");
    assert(js.eval("alpha2At(28,28)").to_string() == "255");
    assert(js.eval("alpha2At(31,31)").to_string() == "255");
    assert(js.eval("alpha2At(27,27)").to_string() == "0");
}
