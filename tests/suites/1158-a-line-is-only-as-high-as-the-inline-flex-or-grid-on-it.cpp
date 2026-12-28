// Phase 1158, finding 1158: a line that holds an `inline-flex` or `inline-grid`
// box is at least as high as the block's `line-height`, as the strut gives
// (CSS 2.1 §10.8.1). The engine's `Display` has no value for the two, so they
// were laid out as block-level boxes and the strut was lost.
//
// Chromium 158, measured on 16 December 2026 in a block with `line-height:
// 20px` holding the box with `line-height: 1` and a 16px font: the box is 16px
// high, and the block after it starts 20px down. The engine gave 16px for the
// four `inline-flex` and `inline-grid` cases and 20px for `inline-block`, which
// was already right.
TEST(a_line_is_only_as_high_as_the_inline_flex_or_grid_on_it) {
    using namespace litebird;

    struct Case { const char* html; float box_height; float next_top; };
    const Case cases[] = {
        {R"HTML(<span id=x style="line-height:1;display:inline-flex">text</span>)HTML", 16, 20},
        {R"HTML(<span id=x style="line-height:1;display:inline-flex"><div>text</div></span>)HTML", 16, 20},
        {R"HTML(<span id=x style="line-height:1;display:inline-grid"><div>text</div></span>)HTML", 16, 20},
        {R"HTML(<span id=x style="line-height:1;display:inline-grid">text</span>)HTML", 16, 20},
        {R"HTML(<span id=x style="line-height:1;display:inline-block">text</span>)HTML", 16, 20},
        // Two inline-flex boxes of a 10px block side by side are on one line, 30px
        // wide each, and an empty inline-flex in a span is 0 high: the line is the
        // strut, so the next block is at 20 (the browser, Chromium 158).
        {R"HTML(<span id=x style="line-height:1;display:inline-flex"><i style="display:block;height:10px;width:30px"></i></span><span style="line-height:1;display:inline-flex"><i style="display:block;height:10px;width:30px"></i></span>)HTML", 10, 20},
        {R"HTML(a<span id=x style="line-height:1;display:inline-flex"></span>b)HTML", 0, 20},
        // A flex or grid container keeps its baseline whatever its overflow; an
        // inline-block with overflow other than visible is aligned by its bottom.
        {R"HTML(<span id=x style="line-height:1;display:inline-flex;overflow:hidden">text</span>)HTML", 16, 20},
        {R"HTML(<span id=x style="line-height:1;display:inline-grid;overflow:hidden">text</span>)HTML", 16, 20},
    };

    for (const Case& c : cases) {
        TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
        const std::string source =
            "<!doctype html>\n<style>body { margin: 0; font: 16px/20px monospace; }</style>\n"
            "<div id=c style=\"line-height:20px\">" + std::string(c.html) + "</div>\n"
            "<div id=n>n</div>\n</body></html>";
        page.load(source.c_str());

        const float box_h = page.js.eval("document.getElementById('x').getBoundingClientRect().height").to_number();
        const float next_top = page.js.eval("document.getElementById('n').getBoundingClientRect().top").to_number();
        if (box_h < c.box_height - 0.01f || box_h > c.box_height + 0.01f) {
            std::cerr << "box height " << box_h << "px, want " << c.box_height << "px in: " << c.html << "\n";
            assert(false);
        }
        if (next_top < c.next_top - 0.01f || next_top > c.next_top + 0.01f) {
            std::cerr << "next block top " << next_top << "px, want " << c.next_top << "px in: " << c.html << "\n";
            assert(false);
        }
    }
}
