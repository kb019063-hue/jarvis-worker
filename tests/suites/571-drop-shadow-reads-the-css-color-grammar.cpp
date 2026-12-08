// Phase 571, finding 571: the drop-shadow colour is read by the CSS grammar.
//
// The old parser recognised a colour only by a `#`/`rgb` prefix sniff, so
// `rebeccapurple`, `hsl()`, `transparent` and `currentcolor` threw the whole
// value away. `Color::try_parse` is the recognition now: named colours,
// `#rgb`/`#rrggbb`, `rgb()`/`rgba()`, `hsl()` in both syntaxes, `transparent`,
// and a colour can no longer be mistaken for an offset nor an offset for a
// colour.

namespace {

void styled_canvas_page(TestPage& page) {
    JsInterpreter& js = page.load("<!DOCTYPE html><html><head><style>"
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

TEST(canvas_filter_drop_shadow_reads_the_full_css_color_grammar) {
    TestPage page;
    JsInterpreter& js = page.js;
    styled_canvas_page(page);
    pixel_reader(js, "cp", 40, 16);

    // A named colour: accepted where the old prefix sniff saw neither `#`
    // nor `rgb` and threw the whole value away.
    draw_square_and_shadow(js, "'drop-shadow(12px 0 rebeccapurple)'");
    assert(js.eval("cp(16, 5)").to_string() == "102,51,153,255");

    // `hsl()`, legacy comma syntax and modern space syntax both.
    js.eval("ck = document.getElementById('c2').getContext('2d');");
    draw_square_and_shadow(js, "'drop-shadow(12px 0 hsl(120, 100%, 50%))'");
    assert(js.eval("cp(16, 5)").to_string() == "0,255,0,255");
    js.eval("ck.filter = 'none'");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    draw_square_and_shadow(js, "'drop-shadow(12px 0 hsl(240 100% 50%))'");
    assert(js.eval("cp(16, 5)").to_string() == "0,0,255,255");

    // Alpha survives, from `rgba()` and from `transparent`: half alpha over
    // the transparent backdrop is the colour at alpha 128, and no alpha at
    // all is nothing — but the value parsed, which the setter echo pins.
    //
    // The green is 135 and not 136 since Phase 947, and that is the measured
    // value rather than a change of mind: a canvas keeps its pixels
    // premultiplied, so 136 at alpha 128 rounds to 68 and back to 135, and
    // Chromium answers `[255,135,0,128]` here — through `drop-shadow` and
    // through a raw `putImageData` of the same colour alike. This assertion
    // pinned 136 because nothing implemented the round trip.
    js.eval("ck.filter = 'none'");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    draw_square_and_shadow(js, "'drop-shadow(12px 0 rgba(255, 136, 0, 0.5))'");
    assert(js.eval("cp(16, 5)").to_string() == "255,135,0,128");
    js.eval("ck.filter = 'none'");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    draw_square_and_shadow(js, "'drop-shadow(12px 0 transparent)'");
    assert(js.eval("cp(16, 5)").to_string() == "0,0,0,0");
    js.eval("ck.filter = 'none'");
    js.eval("ck.filter = 'drop-shadow(12px 0 transparent)'");
    assert(js.eval("ck.filter").to_string() == "drop-shadow(12px 0 transparent)");

    // `#rgb` short hex, and a colour that comes *first* — both were the old
    // parser's only vocabulary, kept as regressions now that the grammar is
    // the CSS one.
    js.eval("ck.filter = 'none'");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    draw_square_and_shadow(js, "'drop-shadow(12px 0 #0f0)'");
    assert(js.eval("cp(16, 5)").to_string() == "0,255,0,255");
    js.eval("ck.filter = 'none'");
    js.eval("ck.clearRect(0, 0, 40, 16)");
    draw_square_and_shadow(js, "'drop-shadow(#0f0 12px 0)'");
    assert(js.eval("cp(16, 5)").to_string() == "0,255,0,255");
}
