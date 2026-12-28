// Phase 1339, finding 1339: `contain` reads the standard's grammar, and a
// contained root or body keeps its background off the canvas.
//
// Phase 244 gave `contain` a grammar that took every keyword it knew and
// dropped the rest, so `contain: paint bogus` in a stylesheet painted as
// `contain: paint`; `contain: inline-size` was not a keyword at all; and the
// value was read from `val` rather than `val_lower`, so `contain: PAINT` was
// ignored outright. The canvas question was wrong in the other direction: the
// body's background reached the canvas whatever the root's or the body's
// `contain`, where Chromium 158 leaves the canvas white for every containment
// but `none`.
//
// Every case below is a pixel or a read-back measured against Chromium 158 at
// 800x600. The canvas pixel is the corner (0,0), which no box covers; the body
// pixel is (400,10), inside the body's own border box. `strict` and `size`
// carry size containment, which this engine does not lay out, so for those two
// only the canvas is asserted -- Chromium moves the body's box, this engine
// does not, and that is a different defect.
TEST(contain_reads_the_standards_grammar_and_off_the_canvas) {
    using namespace litebird;

    // The canvas a page paints: `css` goes in the head, the body is green.
    auto canvas = [](const std::string& css) {
        auto doc = HtmlParser::parse("<html><head><style>" + css +
                                     "</style></head><body>body</body></html>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto root = LayoutTree::build(doc, resolver, 800, 600);
        BitmapRenderer bmp(800, 600);
        bmp.clear(Color::white());
        bmp.render(DisplayList::build(root));
        return std::make_pair(bmp.get_pixel(0, 0), bmp.get_pixel(400, 10));
    };
    const Color green(0, 128, 0);          // CSS `green`
    const Color white(255, 255, 255);

    // --- The canvas question. -------------------------------------------
    //
    // `contain: none` on either element (the initial value) propagates the
    // body's background, and so does no declaration at all.
    assert(canvas("body{background:green}").first == green);
    assert(canvas("html{contain:none} body{background:green}").first == green);
    assert(canvas("body{contain:none;background:green}").first == green);

    // Every containment but `none` on the root keeps the body's background in
    // the body's own box. `inline-size` is one of them, and it is a keyword the
    // engine did not have before this phase.
    assert(canvas("html{contain:layout} body{background:green}").first == white);
    assert(canvas("html{contain:paint} body{background:green}").first == white);
    assert(canvas("html{contain:style} body{background:green}").first == white);
    assert(canvas("html{contain:content} body{background:green}").first == white);
    assert(canvas("html{contain:inline-size} body{background:green}").first == white);
    assert(canvas("html{contain:strict} body{background:green}").first == white);
    // The body contained, the root not, is the WPT pair's own case
    // (`background-color-body-propagation-008`).
    assert(canvas("body{contain:paint;background:green}").first == white);
    assert(canvas("body{contain:layout;background:green}").first == white);

    // The body's green is still painted, in the body's box, for the
    // containments that do not change its size.
    assert(canvas("html{contain:layout} body{background:green}").second == green);
    assert(canvas("html{contain:paint} body{background:green}").second == green);
    assert(canvas("html{contain:inline-size} body{background:green}").second == green);
    assert(canvas("body{contain:paint;background:green}").second == green);

    // --- The grammar. ----------------------------------------------------
    //
    // A value the grammar refuses drops the declaration, so the body's
    // background reaches the canvas as if nothing had been declared.
    assert(canvas("html{contain:paint bogus} body{background:green}").first == green);
    assert(canvas("html{contain:layout bogus} body{background:green}").first == green);
    assert(canvas("body{contain:paint bogus;background:green}").first == green);
    // `strict` and `content` are whole values and take no companion.
    assert(canvas("html{contain:strict paint} body{background:green}").first == green);
    assert(canvas("html{contain:content layout} body{background:green}").first == green);
    assert(canvas("html{contain:content size} body{background:green}").first == green);
    // `size` and `inline-size` are one choice of axes, and no keyword repeats.
    assert(canvas("html{contain:inline-size size} body{background:green}").first == green);
    assert(canvas("html{contain:size inline-size} body{background:green}").first == green);
    assert(canvas("html{contain:layout layout} body{background:green}").first == green);
    assert(canvas("html{contain:inline-size inline-size} body{background:green}").first == green);
    // A keyword is ASCII case-insensitive, as every CSS keyword is.
    assert(canvas("html{contain:PAINT} body{background:green}").first == white);
    assert(canvas("html{contain:Inline-Size} body{background:green}").first == white);

    // --- The read-back. --------------------------------------------------
    //
    // The five keywords read back in the standard's order, not the author's:
    // Chromium 158 stores `paint layout inline-size` as `inline-size layout
    // paint`. The refusals are the same ones the canvas cases above paint.
    TestPage page;
    JsInterpreter& js = page.js;
    auto stored = [&](const char* value) {
        js.eval(std::string("var d = document.createElement('div');"
                            "document.body.appendChild(d);"
                            "d.style.cssText = '';"
                            "d.style.setProperty('contain', '") + value + "');");
        return js.eval("d.style.getPropertyValue('contain')").to_string();
    };
    assert(stored("layout style") == "layout style");
    assert(stored("paint layout inline-size") == "inline-size layout paint");
    assert(stored("size layout style paint") == "size layout style paint");
    assert(stored("inline-size") == "inline-size");
    assert(stored("strict") == "strict");
    assert(stored("content") == "content");
    assert(stored("none") == "none");
    assert(stored("inherit") == "inherit");
    assert(stored("paint bogus").empty());
    assert(stored("inline-size size").empty());
    assert(stored("layout layout").empty());
    assert(stored("strict paint").empty());
    assert(stored("content layout").empty());
    assert(stored("everything").empty());
}
