// Phase 1787, finding 1787. A float that overflows its block bands the following
// sibling's line (CSS 2.1 §9.5: a float belongs to the formatting context it is in,
// not to the block it is written in). `main` kept the band of a float in the block
// that held it, so a float that reached below a block it was inside (the block has
// no height of its own to contain it) did not shorten the line of the block after
// it. Measured against Chromium 158.0.8127.0 on 3 December 2026, at 800 px, in
// `font: 16px/20px serif` with zero margins, by `getBoundingClientRect`:
//   - `<div style="width:300px"><div style="float:left;width:60px;height:100px">`
//     then `<p><span>word here</span></p>`: `word` at x 60 (the engine on `main`: 0);
//   - the same float two blocks down, inside `padding-left:20px` blocks, in a body
//     whose first block has `padding-left:30px`: `word` at x 110, the float's
//     right edge (the engine on `main`: 0);
//   - a float that does not reach below its block (`height:10px` over three lines
//     of text) is no intrusion: `word` at x 0, as on `main` (the control).
TEST(a_float_that_overflows_its_block_bands_the_following_sibling) {
    using namespace litebird;

    // The x of the first text run of `word` in the display list, with the page
    // laid out as the engine lays out a page.
    const auto word_x = [](const std::string& html, const std::string& word) {
        auto doc = HtmlParser::parse(html);
        assert(doc);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        for (const auto& cmd : list.commands()) {
            const auto* text = std::get_if<DrawTextCommand>(&cmd);
            if (text && text->text == word) return static_cast<double>(text->position.x);
        }
        assert(false);
        return -1.0;
    };

    const std::string head = "<!doctype html><html><head><style>body{margin:0;font:16px/20px serif} p{margin:0}</style></head><body>";

    const double a = word_x(head +
        "<div style=\"width:300px\"><div style=\"float:left;width:60px;height:100px\"></div></div>"
        "<p><span>word</span> here</p></body></html>", "word");
    if (a < 59.5 || a > 60.5) {
        std::cerr << "the line after an overflowing float starts at " << a << ", want 60 (Chromium 158)\n";
        assert(false);
    }

    const double b = word_x(head +
        "<div style=\"width:300px;padding-left:30px;padding-top:30px\">"
        "<div style=\"padding-top:10px\"><div style=\"padding-left:20px\">"
        "<div style=\"float:left;width:60px;height:100px\"></div></div></div></div>"
        "<p><span>word</span> here</p></body></html>", "word");
    if (b < 109.5 || b > 110.5) {
        std::cerr << "the line after a float two blocks down starts at " << b << ", want 110 (Chromium 158)\n";
        assert(false);
    }

    const double c = word_x(head +
        "<div style=\"width:300px\"><div style=\"float:left;width:60px;height:10px\"></div>text<br>more<br>again</div>"
        "<p><span>word</span> here</p></body></html>", "word");
    if (c < -0.5 || c > 0.5) {
        std::cerr << "a float that does not overflow moved the line after it to " << c << ", want 0 (Chromium 158)\n";
        assert(false);
    }
}
