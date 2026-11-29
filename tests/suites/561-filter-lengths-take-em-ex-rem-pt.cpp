// Phase 561, finding 561: filter lengths take `em`, `ex`, `rem` and `pt`.
//
// The Phase 406 row's third clause: `parse_length` accepted nothing but `px`
// and a bare zero, so `blur(2pt)` threw the whole value away. A CSS length
// resolves against the canvas element the way §4.12.5.1.1 resolves any length
// in this API: `em` and `ex` against the element's font size, `rem` against
// the document root's, and the absolute units at their CSS-px constants.
//
// The page sets three different font sizes so the units cannot be confused:
// `em` must answer 20px (the `canvas` rule), `rem` 24px (the `html` rule),
// and `9pt` 12px — a resolver that asked the wrong element puts the shadow
// where one of the assertions below is not.

namespace {

void styled_canvas_page(TestPage& page) {
    JsInterpreter& js = page.load("<!DOCTYPE html><html><head><style>"
            "html { font-size: 24px; }"
            "body { font-size: 16px; }"
            "canvas { color: rgb(0, 128, 0); font-size: 20px; }"
            "</style></head><body>"
            "<canvas id=\"em\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"ex\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"rem\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"pt\" width=\"40\" height=\"16\"></canvas>"
            "<canvas id=\"neg\" width=\"40\" height=\"16\"></canvas>"
            "</body></html>");
    js.eval("var ck = document.getElementById('em').getContext('2d');");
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

TEST(canvas_filter_lengths_resolve_em_ex_rem_pt_against_the_element) {
    TestPage page;
    JsInterpreter& js = page.js;
    styled_canvas_page(page);
    pixel_reader(js, "up", 40, 16);

    // `em` is the canvas's font size, 20px by the `canvas` rule — not the
    // body's 16 and not the root's 24. The shadow lands at x = 22..29, so
    // both edges are asserted.
    draw_square_and_shadow(js, "'drop-shadow(1em 0 red)'");
    assert(js.eval("up(24, 5)").to_string() == "255,0,0,255");
    assert(js.eval("up(21, 5)").to_string() == "0,0,0,0");
    assert(js.eval("up(30, 5)").to_string() == "0,0,0,0");

    // `ex` is half the font size: 10px, so the shadow runs x = 12..19.
    js.eval("ck = document.getElementById('ex').getContext('2d');");
    draw_square_and_shadow(js, "'drop-shadow(1ex 0 red)'");
    assert(js.eval("up(14, 5)").to_string() == "255,0,0,255");
    assert(js.eval("up(11, 5)").to_string() == "0,0,0,0");

    // `rem` is the root's font size, 24px by the `html` rule — and the canvas
    // rule's 20px must not reach it. The shadow runs x = 26..33.
    js.eval("ck = document.getElementById('rem').getContext('2d');");
    draw_square_and_shadow(js, "'drop-shadow(1rem 0 red)'");
    assert(js.eval("up(28, 5)").to_string() == "255,0,0,255");
    assert(js.eval("up(25, 5)").to_string() == "0,0,0,0");
    assert(js.eval("up(34, 5)").to_string() == "0,0,0,0");

    // `pt` is 96/72 CSS pixels: 9pt = 12px, the shadow runs x = 14..21.
    js.eval("ck = document.getElementById('pt').getContext('2d');");
    draw_square_and_shadow(js, "'drop-shadow(9pt 0 red)'");
    assert(js.eval("up(16, 5)").to_string() == "255,0,0,255");
    assert(js.eval("up(13, 5)").to_string() == "0,0,0,0");

    // A negative offset is valid CSS — the shadow falls to the left. The
    // square sits at x = 24..31 here, so `1em` = 20px leftward lands the
    // shadow at x = 4..11, clear of the square and of the canvas edge.
    js.eval("ck = document.getElementById('neg').getContext('2d');");
    js.eval("ck.filter = 'drop-shadow(-1em 0 blue)'; ck.fillStyle = '#00ff00'; ck.fillRect(24, 2, 8, 8);");
    assert(js.eval("up(6, 5)").to_string() == "0,0,255,255");

    // `blur` takes the same units: 2pt = 8/3 px is a blur and `2%` is not.
    // The getter answers what was accepted, which is the parse itself — the
    // values a percentage would need do not exist in this API.
    js.eval("ck = document.getElementById('em').getContext('2d');");
    js.eval("ck.filter = 'none'");
    js.eval("ck.filter = 'blur(2pt)'");
    assert(js.eval("ck.filter").to_string() == "blur(2pt)");
    js.eval("ck.filter = 'blur(2%)'");
    assert(js.eval("ck.filter").to_string() == "blur(2pt)");
}
