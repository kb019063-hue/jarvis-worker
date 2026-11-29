// Phase 561, finding 561: drop-shadow's unstated colour is the canvas
// element's colour.
//
// The Phase 406 row kept three clauses of `ctx.filter` open, and this is the
// first: the colour the CSS value does not state was hardcoded opaque black.
// Filter Effects resolves drop-shadow's missing colour to `currentcolor` (the
// CSSWG resolved that for drop-shadow and box-shadow in issue 2766), and
// §4.12.5.1.1 resolves `currentColor` in this API to the computed `color` of
// the canvas element **at the time the colour is specified** — the setter
// call, not the paint — falling back to fully opaque black when the element is
// not in a document.
//
// The assertions are pixel-asserted because the difference between "black"
// and "the element colour" is two channels: a test that asked only whether
// *a* shadow appeared would pass on the old code.

namespace {

/// The styled page the suite resolves against: the `canvas` rule gives the
/// element its own colour and font, the `body` rule what a canvas inherits
/// from its parent, and the `html` rule the root font size `rem` asks for.
/// `em` must answer 20px — the canvas rule, not the body's 16 — which is the
/// tripwire for an environment that resolved against the wrong element.
void styled_canvas_page(TestPage& page) {
    JsInterpreter& js = page.load("<!DOCTYPE html><html><head><style>"
            "html { font-size: 24px; }"
            "body { font-size: 16px; }"
            "canvas { color: rgb(0, 128, 0); font-size: 20px; }"
            "</style></head><body>"
            "<canvas id=\"c\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"c2\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"em\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"ex\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"rem\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"pt\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"neg\" width=\"40\" height=\"16\"></canvas>"
            "</body></html>");
    js.eval("var ck = document.getElementById('c').getContext('2d');");
}

/// One pixel as `r,g,b,a` from whichever context `ck` currently names — the
/// idiom Phase 406's suite uses, with the context deliberately global so a
/// test can swap canvases without rebinding the reader.
void pixel_reader(JsInterpreter& js, const char* fn, int w, int h) {
    js.eval(std::string("var ") + fn + " = function(x, y) { var d = ck.getImageData(0, 0, " +
            std::to_string(w) + ", " + std::to_string(h) + ").data;"
            "var i = (y*" + std::to_string(w) + "+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; };");
}

/// The 8x8 square the shadow silhouettes — green, so a red shadow reads
/// unambiguously — with `filter` set first.
void draw_square_and_shadow(JsInterpreter& js, const std::string& filter) {
    js.eval("ck.filter = " + filter + "; ck.fillStyle = '#00ff00'; ck.fillRect(2, 2, 8, 8);");
}

} // namespace

TEST(canvas_filter_drop_shadow_defaults_to_the_canvas_element_colour) {
    TestPage page;
    JsInterpreter& js = page.js;
    styled_canvas_page(page);
    pixel_reader(js, "sp", 40, 16);

    // No colour stated: the shadow is the canvas element's own colour, green
    // by the `canvas` rule, and not the opaque black the old parser hardcoded.
    // The square and an untouched pixel are the controls — without them an
    // engine that painted every shadow black would still look right here.
    draw_square_and_shadow(js, "'drop-shadow(12px 0)'");
    assert(js.eval("sp(16, 5)").to_string() == "0,128,0,255");  // the shadow
    assert(js.eval("sp(5, 5)").to_string() == "0,255,0,255");   // the square
    assert(js.eval("sp(30, 5)").to_string() == "0,0,0,0");      // untouched
}
