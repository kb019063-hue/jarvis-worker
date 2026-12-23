// Phase 1352, finding 1352: `letter-spacing` and `word-spacing` reach SVG
// `<text>`, which read neither of them (docs/tasks/1320-the-rest-of-the-two-word-
// separations.md, the SVG half).
//
// Phase 1320 made both properties reach the width a line is measured at and the
// pen the painter moves for CSS text. SVG text is drawn by `SvgRenderer` through
// its own `CanvasRenderingContext2D`, whose `letterSpacing`/`wordSpacing` are the
// *Canvas* attributes of Phase 417 and not the element's computed style, so a
// `<text style="letter-spacing:40px">AB</text>` painted the ink of `AB` and
// nothing moved. Measured 22 December 2026 from the engine's own PNG path
// (`build/litebird --render-png`), before this phase: `AB` at 40px painted ink
// columns 10-61, and with `letter-spacing: 40px` the same 10-61.
//
// Chromium 158.0.0, read through `tools/watch/chrome.sh` on the same day, on a
// page of `<text>` elements at 40px DejaVu Sans:
//
//   AB, letter-spacing: 40px      len 54.813 -> 134.813   (+80, two characters)
//   AB, letter-spacing: -10px     len 54.813 -> 34.813    (-20)
//   AB, letter-spacing: 1em       len 54.813 -> 134.813   (the element's 40px)
//   A B, word-spacing: 39.5       len 67.031 -> 107.031   (+39.5, the space)
//   AB, text-anchor=end x=400     rect x 345.188 -> 265.188 (-80, both)
//   AB, text-anchor=middle x=200  rect x 172.594 -> 132.594 (-40, half of it)
//   AB<tspan>CD</tspan>, ls 40px   len 272.844, the same as `ABCD` in one run
//
// So SVG text follows the CSS rule Phase 1320 established — a gap after every
// character, the last one included, and a space taking the word spacing as well
// — and an anchor centres or ends on that whole advance, trailing gap included.
// A Canvas 2D context counts one gap fewer (between characters), which is what
// the engine's context answered, and it also put that gap after the wrong
// character: `apply_text_spacing` widened the glyph of the character the gap
// follows, and the pen reaches the next glyph through the advance of the glyph
// *before* it, so a pair of letters painted with no gap at all. That is the
// second half of this phase and the canvas case at the end.
//
// The engine's own face is not Chromium's, so the assertions are the x-advance
// differences, which are exact pixels, and not the absolute ink.
TEST(letter_spacing_and_word_spacing_reach_svg_text) {
    using namespace litebird;

    // ---- 1. Ink columns of one `<text>`, straight from the SVG rasterizer ----
    const auto render_svg = [](const std::string& body) {
        const std::string html =
            "<!doctype html><html><body style=\"margin:0\">"
            "<svg id=\"s\" width=\"600\" height=\"120\" xmlns=\"http://www.w3.org/2000/svg\" "
            "font-family=\"DejaVu Sans\" font-size=\"40\">" + body + "</svg></body></html>";
        auto doc = HtmlParser::parse(html);
        assert(doc);
        auto el = doc->get_element_by_id("s");
        assert(el);
        auto img = SvgRenderer::render(el, 600.0f, 120.0f);
        assert(img && img->is_valid());
        return img;
    };
    const auto ink = [](const std::shared_ptr<ImageData>& img) {
        int lo = 1 << 30, hi = -1;
        for (int y = 0; y < img->height; ++y) {
            for (int x = 0; x < img->width; ++x) {
                if ((img->get_pixel(x, y) >> 24) != 0) {
                    lo = std::min(lo, x);
                    hi = std::max(hi, x);
                }
            }
        }
        return std::pair<int, int>{lo, hi};
    };

    const auto plain = ink(render_svg("<text x=\"10\" y=\"60\">AB</text>"));
    assert(plain.second > plain.first);
    // The first glyph stays where it was: spacing is a distance after a
    // character, not before it.
    assert(plain.first == 10);

    // ---- 2. A gap after every character, the last one included --------------
    const auto spaced = ink(render_svg("<text x=\"10\" y=\"60\" style=\"letter-spacing:40px\">AB</text>"));
    assert(spaced.first == plain.first);
    // Two characters, two gaps: the ink of the second glyph moves by 40, and the
    // trailing gap is in the advance without being ink.
    assert(spaced.second - plain.second == 40);
    // A negative spacing closes the same way (Chromium: -20 on the advance of
    // two characters).
    const auto tight = ink(render_svg("<text x=\"10\" y=\"60\" style=\"letter-spacing:-10px\">AB</text>"));
    assert(plain.second - tight.second == 10);

    // ---- 3. `em` is the element's own font size, whatever order it is written
    const auto em = ink(render_svg("<text x=\"10\" y=\"60\" style=\"letter-spacing:1em\">AB</text>"));
    assert(em.second == spaced.second);
    // Written before the font size it depends on, it is still 40px.
    const auto em_first = ink(
        render_svg("<text x=\"10\" y=\"60\" style=\"letter-spacing:1em;font-size:40px\">AB</text>"));
    assert(em_first.second == spaced.second);

    // ---- 4. The presentation attribute is the same declaration --------------
    const auto attr = ink(render_svg("<text x=\"10\" y=\"60\" letter-spacing=\"40\">AB</text>"));
    assert(attr.second == spaced.second);
    assert(attr.first == plain.first);

    // ---- 5. Word spacing is the space's own gap, on top of nothing ----------
    const auto words = ink(render_svg("<text x=\"10\" y=\"60\">A B</text>"));
    const auto wide = ink(render_svg("<text x=\"10\" y=\"60\" word-spacing=\"39.5\">A B</text>"));
    assert(words.first == wide.first);
    // 39.5px lands on a whole ink column one way or the other.
    const int word_shift = wide.second - words.second;
    assert(word_shift >= 39 && word_shift <= 40);

    // ---- 6. An anchor is the whole advance, trailing gap included -----------
    // Chromium puts `text-anchor="end"` of `AB` at x=400 at rect.x 345.188, and
    // at 265.188 with the 40px spacing: the two gaps are inside the advance the
    // end anchors on. Without the trailing gap the shift would be 40, not 80.
    const auto end_plain = ink(render_svg("<text x=\"400\" y=\"60\" text-anchor=\"end\">AB</text>"));
    const auto end_spaced = ink(render_svg(
        "<text x=\"400\" y=\"60\" text-anchor=\"end\" letter-spacing=\"40\">AB</text>"));
    assert(end_plain.first - end_spaced.first == 80);
    // `middle` moves by half of it (Chromium: 172.594 -> 132.594).
    const auto mid_plain = ink(render_svg("<text x=\"200\" y=\"60\" text-anchor=\"middle\">AB</text>"));
    const auto mid_spaced = ink(render_svg(
        "<text x=\"200\" y=\"60\" text-anchor=\"middle\" letter-spacing=\"40\">AB</text>"));
    assert(mid_plain.first - mid_spaced.first == 40);

    // ---- 7. A `<tspan>` inherits it, and the run after it starts past the gap
    // Chromium measures `AB<tspan>CD</tspan>` at 272.844 with the spacing, the
    // same as `ABCD` in one run: the trailing gap of `B` is what carries the
    // pen to `C`.
    const auto runs = ink(render_svg(
        "<text x=\"10\" y=\"60\" letter-spacing=\"40\">AB<tspan>CD</tspan></text>"));
    const auto one = ink(render_svg("<text x=\"10\" y=\"60\" letter-spacing=\"40\">ABCD</text>"));
    assert(std::abs(runs.second - one.second) <= 1);
    // A `<tspan>` that names the spacing changes only its own characters
    // (Chromium: 82.031 -> 122.766 on `ABC` with `B` inside it).
    const auto plain_abc = ink(render_svg("<text x=\"10\" y=\"60\">ABC</text>"));
    const auto span_abc = ink(render_svg(
        "<text x=\"10\" y=\"60\">A<tspan letter-spacing=\"40\">B</tspan>C</text>"));
    assert(span_abc.second - plain_abc.second >= 40 && span_abc.second - plain_abc.second <= 41);

    // ---- 8. It reaches the page: the same text through layout and paint -----
    {
        const std::string html =
            "<!doctype html><html><body style=\"margin:0;background:#fff\">"
            "<svg width=\"600\" height=\"120\" xmlns=\"http://www.w3.org/2000/svg\" "
            "font-family=\"DejaVu Sans\" font-size=\"40\">"
            "<text x=\"10\" y=\"60\" style=\"letter-spacing:40px\">AB</text>"
            "</svg></body></html>";
        auto doc = HtmlParser::parse(html);
        assert(doc);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 600.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 600.0f, 600.0f);
        assert(root);
        BitmapRenderer bmp(600, 600);
        bmp.clear(Color::white());
        bmp.render(DisplayList::build(root));
        int hi = -1;
        for (int y = 20; y < 90; ++y) {
            for (int x = 0; x < 600; ++x) {
                const Color c = bmp.get_pixel(x, y);
                if (c.r < 200 || c.g < 200 || c.b < 200) hi = std::max(hi, x);
            }
        }
        // 10 + the ink of `AB` (52 columns) + the 40px gap, plus the pixel the
        // page's own placement adds: the second glyph is past column 95 and was
        // not before this phase.
        assert(hi >= 95 && hi <= 105);
    }

    // ---- 9. Canvas 2D puts the gap between characters, where this engine put
    // it one character late. `ABC` at 40px with `letterSpacing: 20px` has two
    // gaps, and the ink of `C` moves by 40; the engine moved it by 20, because
    // the widening landed on the glyph of the character the gap follows rather
    // than on the one before it.
    {
        TestPage page;
        page.js.load_page(
            "<!doctype html><html><body><canvas id=\"c\" width=\"400\" height=\"100\"></canvas>"
            "</body></html>");
        page.js.notify_document_loaded();
        const double plain_hi = page.js.eval(
            "var g = document.getElementById('c').getContext('2d');"
            "g.fillStyle = '#000'; g.font = '40px \"DejaVu Sans\"';"
            "g.fillText('ABC', 10, 60);"
            "function ink_hi(){ var d = g.getImageData(0, 0, 400, 100).data; var hi = -1;"
            "  for (var i = 3; i < d.length; i += 4) if (d[i] > 0) { var px = (i - 3) / 4 % 400;"
            "    if (px > hi) hi = px; } return hi; }"
            "ink_hi()").to_number();
        const double spaced_hi = page.js.eval(
            "g.clearRect(0, 0, 400, 100); g.letterSpacing = '20px';"
            "g.fillText('ABC', 10, 60); ink_hi()").to_number();
        assert(plain_hi > 80 && plain_hi < 95);
        assert(spaced_hi - plain_hi == 40);
    }
}
