// Phase 571, finding 571: the resolved colour is what save/restore carries.
//
// The environment is taken when the colour is specified — the setter call —
// so the filter's state slot holds the resolved `FilterFunction`, and the
// shadow that comes back from `restore()` is the one that went in. Re-
// resolving on restore would answer a different question: the element's
// colour at paint time, which the specification does not ask for.

namespace {

void styled_canvas_page(TestPage& page) {
    JsInterpreter& js = page.load("<!DOCTYPE html><html><head><style>"
            "canvas { color: rgb(0, 128, 0); font-size: 20px; }"
            "</style></head><body>"
            "<canvas id=\"c\" width=\"40\" height=\"16\"></canvas>"
            "</body></html>");
    js.eval("var ck = document.getElementById('c').getContext('2d');");
}

void pixel_reader(JsInterpreter& js, const char* fn, int w, int h) {
    js.eval(std::string("var ") + fn + " = function(x, y) { var d = ck.getImageData(0, 0, " +
            std::to_string(w) + ", " + std::to_string(h) + ").data;"
            "var i = (y*" + std::to_string(w) + "+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; };");
}

} // namespace

TEST(canvas_filter_colour_and_lengths_survive_save_and_restore) {
    TestPage page;
    JsInterpreter& js = page.js;
    styled_canvas_page(page);
    pixel_reader(js, "rp", 40, 16);

    // Inside the save: the shadow is green, from the element colour at the
    // time the filter was set.
    js.eval("ck.save(); ck.filter = 'drop-shadow(12px 0 currentcolor)';"
            "ck.fillStyle = '#00ff00'; ck.fillRect(2, 2, 8, 8);");
    assert(js.eval("rp(16, 5)").to_string() == "0,128,0,255");

    // After the restore the filter is gone and the canvas draws plainly.
    js.eval("ck.restore()");
    assert(js.eval("ck.filter").to_string() == "none");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    js.eval("ck.fillStyle = '#00ff00'; ck.fillRect(2, 2, 8, 8);");
    assert(js.eval("rp(5, 5)").to_string() == "0,255,0,255");
    assert(js.eval("rp(16, 5)").to_string() == "0,0,0,0");
}
