// Phase 571, finding 571: `currentcolor` is the element colour, fixed when
// the setter runs.
//
// §4.12.5.1.1 resolves `currentColor` in this API to the computed `color` of
// the canvas element at the time the colour is specified — the setter call —
// so a filter set while the element is green keeps painting green after the
// element is recoloured. Before this phase the keyword was not recognised at
// all: the whole value was ignored and no shadow appeared.

namespace {

/// The styled page the suite resolves against; the same page the other
/// Phase 571 suites load, so a rule change in one cannot reach another.
void styled_canvas_page(TestPage& page) {
    JsInterpreter& js = page.load("<!DOCTYPE html><html><head><style>"
            "html { font-size: 24px; }"
            "body { font-size: 16px; }"
            "canvas { color: rgb(0, 128, 0); font-size: 20px; }"
            "</style></head><body>"
            "<canvas id=\"c\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"c2\" width=\"40\" height=\"16\"></canvas>"
            "</body></html>");
    js.eval("var ck = document.getElementById('c').getContext('2d');");
}

void pixel_reader(JsInterpreter& js, const char* fn, int w, int h) {
    js.eval(std::string("var ") + fn + " = function(x, y) { var d = ck.getImageData(0, 0, " +
            std::to_string(w) + ", " + std::to_string(h) + ").data;"
            "var i = (y*" + std::to_string(w) + "+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; };");
}

void draw_square_and_shadow(JsInterpreter& js, const std::string& filter) {
    js.eval("ck.filter = " + filter + "; ck.fillStyle = '#00ff00'; ck.fillRect(2, 2, 8, 8);");
}

} // namespace

TEST(canvas_filter_drop_shadow_currentcolor_is_the_element_colour_at_set_time) {
    TestPage page;
    JsInterpreter& js = page.js;
    styled_canvas_page(page);
    pixel_reader(js, "sp", 40, 16);

    // The keyword, spelled out, is the element colour — green by the rule.
    js.eval("ck = document.getElementById('c2').getContext('2d');");
    draw_square_and_shadow(js, "'drop-shadow(12px 0 currentcolor)'");
    assert(js.eval("sp(16, 5)").to_string() == "0,128,0,255");
    assert(js.eval("sp(5, 5)").to_string() == "0,255,0,255");

    // "At the time the colour is specified": the colour is fixed when the
    // setter runs. Recolouring the element afterwards — then drawing —
    // repaints with the colour the filter already carries, not the new one.
    js.eval("ck.filter = 'none'");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    js.eval("ck.filter = 'drop-shadow(12px 0)'");
    js.eval("document.getElementById('c2').style.color = 'rgb(64, 0, 64)'");
    js.eval("ck.fillStyle = '#00ff00'; ck.fillRect(2, 2, 8, 8);");
    assert(js.eval("sp(16, 5)").to_string() == "0,128,0,255");
}
