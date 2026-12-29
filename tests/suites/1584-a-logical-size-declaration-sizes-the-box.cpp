// Phase 1584, finding 1584: a logical size declaration sizes the box, and the
// logical names answer the used size. `inline-size`, `block-size`,
// `min-inline-size`, `max-inline-size`, `min-block-size` and `max-block-size`
// are the physical properties on the writing mode's axes (CSS Logical 1 §4,
// CSS Writing Modes 3 §6): this engine's cascade dropped all six, so
// `inline-size: 50px` laid out a 300px block, an ignored `max-inline-size`
// left the box at 300 and `min-block-size: 40px` left an empty box 0 tall --
// while `getComputedStyle(el).inlineSize`/`blockSize` answered `auto` where a
// browser answers the used length.
//
// Every reading below was taken through the same script from Chromium
// 158.0.8127.0 (`/tmp/us2/p{,c}.js`), on a 300px block with
// `font: 10px/12px monospace` and one character of text. The two vertical
// cases are the ones this engine cannot finish: its layout is horizontal, so
// the axis a logical size maps onto is right and the other is the width of the
// block rather than the text's, which is row 930's own vertical-mode bullet and
// not this phase. Everything in `horizontal-tb` agrees whole.
TEST(a_logical_size_declaration_sizes_the_box) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        function box(css, text) {
            var d = document.createElement('div');
            d.setAttribute('style', css);
            if (text !== false) d.textContent = 'x';
            document.body.appendChild(d);
            return d;
        }
        var cases = {};
        cases.ruler = box('font:10px/12px monospace');   // the block every other box is measured in
    )JS");
    // The wrap is the body, so give it the width and the font the measurements
    // were taken in; the block each case sits in is 300px wide.
    js.eval("document.body.setAttribute('style', 'margin:0;width:300px;font:10px/12px monospace');"
            "document.body.removeChild(cases.ruler);");
    auto box_of = [&](const char* name, const char* css, const char* text = "true") {
        js.eval(std::string("cases.") + name + " = (function () { var d = document.createElement('div');"
                            " d.setAttribute('style', '" + css + "');"
                            " if (" + text + ") d.textContent = 'x';"
                            " document.body.appendChild(d); return d; })();");
    };
    auto read = [&](const char* name, const char* what) {
        return js.eval(std::string("(function (d) { var cs = getComputedStyle(d);"
                                   " return d.getBoundingClientRect().width + 'x' + d.getBoundingClientRect().height"
                                   " + ' ' + cs.width + '/' + cs.height + ' ' + cs.inlineSize + '/' + cs.blockSize;"
                                   " })(cases.") + name + ")").to_string();
    };

    // The inline axis in `horizontal-tb` is the width: the declaration sizes
    // the box, a shrink-to-fit box included, and the two bounds clamp it. The
    // reads answer the box that was made, under every one of the four names.
    box_of("inline", "inline-size: 50px");
    box_of("block", "block-size: 25px");
    box_of("shrink", "display: inline-block; inline-size: 50px");
    box_of("max_inline", "max-inline-size: 40px");
    box_of("min_inline", "width: 10px; min-inline-size: 40px");
    assert(read("inline", "") == "50x12 50px/12px 50px/12px");
    assert(read("block", "") == "300x25 300px/25px 300px/25px");
    assert(read("shrink", "") == "50x12 50px/12px 50px/12px");
    assert(read("max_inline", "") == "40x12 40px/12px 40px/12px");
    assert(read("min_inline", "") == "40x12 40px/12px 40px/12px");

    // The block axis is the height, and a bound on it clamps a box whose
    // content would be shorter -- an empty one included.
    box_of("min_block", "min-block-size: 40px");
    box_of("max_block", "max-block-size: 5px");
    box_of("empty_min_block", "min-block-size: 40px", "false");
    assert(read("min_block", "") == "300x40 300px/40px 300px/40px");
    assert(read("max_block", "") == "300x5 300px/5px 300px/5px");
    assert(read("empty_min_block", "") == "300x40 300px/40px 300px/40px");

    // The writing mode an element ends with decides the axis, whatever order
    // the two declarations were written in (Chromium 158 lays both the same):
    // `inline-size` is then the height and `block-size` the width.
    box_of("vertical_inline", "writing-mode: vertical-rl; inline-size: 50px");
    box_of("vertical_block", "writing-mode: vertical-rl; block-size: 25px");
    box_of("late_mode", "inline-size: 50px; writing-mode: vertical-rl");
    assert(js.eval("getComputedStyle(cases.vertical_inline).height").to_string() == "50px");
    assert(js.eval("getComputedStyle(cases.vertical_inline).inlineSize").to_string() == "50px");
    assert(js.eval("getComputedStyle(cases.vertical_block).width").to_string() == "25px");
    assert(js.eval("getComputedStyle(cases.vertical_block).blockSize").to_string() == "25px");
    assert(js.eval("getComputedStyle(cases.late_mode).height").to_string() == "50px");
    assert(js.eval("getComputedStyle(cases.late_mode).inlineSize").to_string() == "50px");
}
