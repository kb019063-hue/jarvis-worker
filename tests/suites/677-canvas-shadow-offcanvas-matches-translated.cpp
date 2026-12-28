// Phase 670, finding 670: the shadow an off-canvas shape casts inside is the
// same shadow its on-canvas translation casts.
//
// Nothing about the blur knows where the bitmap ends: the capture's bounding
// box plus the blur's reach is padded transparent, and the padded blur of a
// source is exact wherever the buffer covers the kernel's support. So the
// shadow of a square at (-8,-8) offset by (8,8) must equal, pixel for pixel,
// the shadow of the same square at (0,0) with no offset — everywhere outside
// the second square, which paints over its own shadow. Asserting the equality
// needs no magic constants: if the capture dropped or shifted anything, the
// two fields would disagree somewhere.
TEST(canvas_shadow_offcanvas_equals_translated_oncanvas) {
    TestPage page;
    JsInterpreter& js = page.js;

    // Canvas A: the square is entirely off-canvas, offset onto it, blurred.
    js.eval("var ca = document.createElement('canvas'); ca.width = 24; ca.height = 24;"
            "var ctxA = ca.getContext('2d');"
            "ctxA.shadowColor = '#000000'; ctxA.shadowBlur = 2;"
            "ctxA.shadowOffsetX = 8; ctxA.shadowOffsetY = 8;"
            "ctxA.fillStyle = '#ffffff'; ctxA.fillRect(-8,-8,4,4);");
    // Canvas B: the same square on-canvas, no offset, same blur.
    js.eval("var cb = document.createElement('canvas'); cb.width = 24; cb.height = 24;"
            "var ctxB = cb.getContext('2d');"
            "ctxB.shadowColor = '#000000'; ctxB.shadowBlur = 2;"
            "ctxB.fillStyle = '#ffffff'; ctxB.fillRect(0,0,4,4);");
    js.eval("function alphaAAt(x,y) { var d = ctxA.getImageData(0,0,24,24).data;"
            "return d[(y*24+x)*4+3]; }"
            "function shadowsMatch() { var da = ctxA.getImageData(0,0,24,24).data;"
            "var db = ctxB.getImageData(0,0,24,24).data; var bad = 0;"
            "for (var y = 0; y < 24; y++) { for (var x = 0; x < 24; x++) {"
            "  if (x < 4 && y < 4) continue;"
            "  var i = (y*24+x)*4+3;"
            "  if (da[i] !== db[i]) bad++; } }"
            "return bad; }");

    // Not a trivial pass: the translated shadow really is there.
    assert(js.eval("alphaAAt(5,5)").to_string() != "0");
    assert(js.eval("alphaAAt(2,2)").to_string() != "0");
    // And it matches the on-canvas shadow everywhere outside B's square.
    assert(js.eval("shadowsMatch()").to_string() == "0");
}
