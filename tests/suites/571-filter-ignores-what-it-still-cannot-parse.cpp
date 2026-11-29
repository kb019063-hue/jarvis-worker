// Phase 571, finding 571: what the filter parser still refuses, it refuses.
//
// Widening the colour and length grammars must not widen anything else:
// `url()` stays open — an SVG `<filter>` reference is a separate phase — and
// a percentage, an unknown unit, a second colour and a bare non-zero number
// still leave the previous filter in place, per the specification's
// "ignored".

namespace {

void styled_canvas_page(TestPage& page) {
    JsInterpreter& js = page.load("<!DOCTYPE html><html><head><style>"
            "canvas { color: rgb(0, 128, 0); font-size: 20px; }"
            "</style></head><body>"
            "<canvas id=\"c\" width=\"40\" height=\"16\"></canvas>"
            "</body></html>");
    js.eval("var ck = document.getElementById('c').getContext('2d');");
}

} // namespace

TEST(canvas_filter_ignores_the_value_it_still_cannot_parse) {
    TestPage page;
    JsInterpreter& js = page.js;
    styled_canvas_page(page);

    // `url()` in three spellings, and the malformed values around it. Each is
    // checked on its own so a parser that happens to reject one cannot carry
    // the others; an invalid value is ignored, leaving the previous one.
    js.eval("ck.filter = 'invert(1)'");
    for (const char* bad : {"'url(#f)'", "'url(\"#f\")'", "'url(#f blur(2px))'",
                            "'drop-shadow(10px)'", "'drop-shadow(currentcolor)'",
                            "'drop-shadow(10px 10% blue)'", "'drop-shadow(1cqw 0 blue)'",
                            "'drop-shadow(1em 0 rgb(1, 2, 3) rgb(4, 5, 6))'"}) {
        js.eval(std::string("ck.filter = ") + bad);
        assert(js.eval("ck.filter").to_string() == "invert(1)");
    }

    // A bare number is still only zero: `blur(2)` is not a length, and
    // `drop-shadow(1 2)` is not two offsets, whatever units the element has.
    js.eval("ck.filter = 'blur(2)'");
    assert(js.eval("ck.filter").to_string() == "invert(1)");
    js.eval("ck.filter = 'drop-shadow(1 2 blue)'");
    assert(js.eval("ck.filter").to_string() == "invert(1)");

    // `0` stands alone, any unit or none, and a zero-offset shadow hides
    // under the square that cast it — the parse is what the getter pins.
    js.eval("ck.filter = 'none'");
    js.eval("ck.filter = 'drop-shadow(0 0 blue)'");
    assert(js.eval("ck.filter").to_string() == "drop-shadow(0 0 blue)");
}
