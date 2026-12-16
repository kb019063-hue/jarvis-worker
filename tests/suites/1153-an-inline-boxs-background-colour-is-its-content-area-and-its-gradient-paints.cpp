// Phase 1153, finding 1153: an inline box's background colour was painted over
// its whole line box, where the browser paints the font's content area — the
// rows `round(ascent) + round(descent)` reach, half the leading below the line
// box's top (CSS 2.1 section 10.6.1) — and a gradient on such a box was not
// painted at all. The colour fix is the painter's: it already had
// `inline_content_area`, and the space path and the word path now paint the
// own colour there. The gradient needed two mends. In layout, an inline box's
// background layers never travelled to the fragments of its text: the
// `collect_items` merge folded only the colour, the radius, the decoration and
// the border into a descendant's style, so a `<span>`'s gradient arrived at
// paint time with no layers at all, however it was declared. In paint, the
// layers now draw over the box's content area — once per line for the box,
// merged out of its fragments' areas, so the ramp runs across the box's words
// instead of restarting at each one.
//
// A box that wraps is one background over a strip: its lines stood one after
// another with no space between, and each line samples the ramp of the whole
// strip, clipped to the band that line's fragments merge into. On the metrics
// this sandbox's monospace face resolves (advance 9.625px, content 19 rows),
// Chromium 158 puts the red|blue edge of `linear-gradient(to right,
// rgb(255,0,0) 50%, rgb(0,0,255) 50%)` on `ab cd ef / gh ij` in an 80px host
// (lines 77px and 48px) at x62.5 — half of 125, six pixels before the first
// line's end — and paints the second line blue from edge to edge. The asserts
// below hold the strip model on any face: the band keeps the content area's
// rows and the text's own width, the ramp's edge stands at its stop, no red
// stands past it, and the second line's band is blue to its last pixel —
// where a per-line ramp paints half of it red.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 16 December 2026 at 800x600. Every expected
// pixel below is the browser's on that trial. Which face `monospace` resolves
// to is the host's — the engine walks the system font directories, and two
// hosts need not hold the same faces — so every position is read off the
// render (the band's own bounding box) and judged against the rule with the
// numbers the painter itself uses (`FontRenderer::instance()`, as suite
// 1106's does), never against this host's pixel coordinates. The
// engine-wide render diff over the 78 conformance pages loses nothing.
//
// Still open, and not asserted here: a real inline element's `url()` picture
// is not painted
// (docs/tasks/1106-a-real-inline-elements-url-picture-is-not-painted.md);
// `repeating-linear-gradient` rasterizes no gradient pixels anywhere, on plain
// blocks as well, so a repeating layer on an inline box paints none either.
// A line-height smaller than the content area (the task's 16px cell, whose
// band the browser clamps at the line box's top) has its geometry from the
// line box, not from this rule alone, and is left to the trial pages; the
// height of a wrapped strip's ramp (vertical and angled gradients on a
// wrapped box) is a question for a trial of its own.
TEST(an_inline_boxs_background_colour_is_its_content_area_and_its_gradient_paints) {
    using namespace litebird;

    constexpr int kW = 100;
    constexpr int kH = 60;
    const Color page(1, 2, 3, 255);
    const Color green(0, 128, 0, 255);
    const Color red(255, 0, 0, 255);
    const Color blue(0, 0, 255, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}" + css +
                                     "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };

    // The metrics the painter itself uses: `inline_content_area` asks the same
    // two numbers of the same face, and the fragments' widths are
    // `measure_text`'s, rounded to a whole pixel where they are painted.
    FontRenderer& fonts = FontRenderer::instance();
    const auto [ascent, descent] = fonts.em_ascent_descent(16.0f, 400, "monospace", false, 5);
    const int content = static_cast<int>(std::lround(ascent)) + static_cast<int>(std::lround(descent));
    const float advance = fonts.measure_text("a", 16.0f, 400, "monospace", false, true);
    const float space_w = fonts.measure_text(" ", 16.0f, 400, "monospace", false, true);
    auto top_of = [&](int line_height) { return static_cast<int>(std::floor((line_height - content) / 2.0f)); };
    auto text_width = [&](const std::string& text) {
        return fonts.measure_text(text, 16.0f, 400, "monospace", false, true);
    };

    // The bounding box of `color` within the window (x0..x1, y0..y1): where the
    // band the case asks about actually stands. A band that painted nothing
    // answers an empty box outside the window, which every assert rejects.
    struct Box {
        int x0, x1, y0, y1;
        bool empty;
    };
    auto scan = [&](const BitmapRenderer& bmp, const Color& color, int wx0, int wx1, int wy0, int wy1) {
        Box box{wx1 + 1, wx0 - 1, wy1 + 1, wy0 - 1, true};
        for (int y = wy0; y <= wy1; ++y)
            for (int x = wx0; x <= wx1; ++x)
                if (bmp.get_pixel(x, y) == color) {
                    box.x0 = std::min(box.x0, x);
                    box.x1 = std::max(box.x1, x);
                    box.y0 = std::min(box.y0, y);
                    box.y1 = std::max(box.y1, y);
                    box.empty = false;
                }
        return box;
    };
    // The colour cases' common judgment: the band is `content` rows tall — the
    // content area, not the line box — the text's own width across, and stands
    // half the leading into the line box (the engine floors the half-leading,
    // and a face's fragment placement may round it either way, so the centre
    // is judged within a pixel).
    auto judge_band = [&](const BitmapRenderer& bmp, const Color& color, const char* what, const std::string& text,
                          int lh, int y0, int x0, int x1, int yy0, int yy1) {
        const Box box = scan(bmp, color, x0, x1, yy0, yy1);
        const int w = static_cast<int>(std::lround(text_width(text)));
        std::fprintf(stderr, "DBG %s: box x%d..%d y%d..%d (empty %d), w %d, content %d, top_of %d, y0 %d\n", what, box.x0,
                    box.x1, box.y0, box.y1, box.empty ? 1 : 0, w, content, top_of(lh), y0);
        assert(!box.empty);
        assert(box.y1 - box.y0 + 1 == content);
        assert(box.x1 - box.x0 + 1 == w);
        assert(std::abs((box.y0 + content / 2) - (y0 + lh / 2)) <= 2);
        return box;
    };
    // The gradient cases' common judgment: the ramp's edge stands at its stop
    // (within the pixel the sample lands on), and no red stands past it —
    // which is where a ramp that restarted at each word or each line paints.
    auto judge_ramp = [&](const BitmapRenderer& bmp, const char* what, float stop, int wx0, int wx1, int wy0,
                          int wy1) {
        const Box r = scan(bmp, red, wx0, wx1, wy0, wy1);
        const Box b = scan(bmp, blue, wx0, wx1, wy0, wy1);
        std::fprintf(stderr, "DBG %s: red x%d..%d y%d..%d, blue x%d..%d y%d..%d, stop %.2f\n", what, r.x0, r.x1, r.y0, r.y1,
                    b.x0, b.x1, b.y0, b.y1, stop);
        assert(!r.empty && !b.empty);
        assert(b.y1 - b.y0 + 1 == content);
        assert(r.y1 - r.y0 + 1 == content);
        assert(std::abs(b.x0 - static_cast<int>(std::lround(stop))) <= 1);
        assert(r.x1 < b.x0);
        assert(r.x0 >= wx0);
        assert(b.x1 <= wx1);
        return std::pair<Box, Box>{r, b};
    };

    // The own colour over the content area, at three line-heights of the task's
    // table. On this host's face: 19 rows at rows 0 (20px), 5 (30px) and 10
    // (40px), 39 pixels wide for `host`.
    if (top_of(20) >= 0) {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:20px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        const Box box = judge_band(bmp, green, "lh20", "host", 20, 0, 0, kW - 1, 0, kH - 1);
        assert(box.x0 == 0);
        assert(bmp.get_pixel(box.x1 + 1, box.y0 + content / 2) == page);
        assert(bmp.get_pixel(box.x1 + 7, box.y0 + content / 2) == page);
    }
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:30px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        const Box box = judge_band(bmp, green, "lh30", "host", 30, 0, 0, kW - 1, 0, kH - 1);
        assert(box.x0 == 0);
        assert(bmp.get_pixel(0, box.y0 - 1) == page);
        assert(bmp.get_pixel(0, box.y1 + 1) == page);
        assert(bmp.get_pixel(box.x1 + 7, box.y0 + content / 2) == page);
    }
    if (top_of(40) >= 0) {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:40px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        const Box box = judge_band(bmp, green, "lh40", "host", 40, 0, 0, kW - 1, 0, kH - 1);
        assert(box.x0 == 0);
        assert(bmp.get_pixel(0, box.y0 - 1) == page);
        assert(bmp.get_pixel(0, box.y1 + 1) == page);
    }

    // A gradient on a span, declared in the shorthand: the band is the same
    // content area, and the ramp's hard edge stands at half the band — red
    // before it, blue after it, and no red past the edge.
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render(
            "span{background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:30px;font:16px monospace;color:transparent}",
            "<span>host</span>");
        assert(top_of(30) >= 0);
        const float wf = text_width("host");
        const auto [r, b] = judge_ramp(bmp, "span grad", 0.5f * wf, 0, kW - 1, 0, kH - 1);
        assert(std::abs(r.y0 - top_of(30)) <= 1);
        assert(std::abs(b.y0 - top_of(30)) <= 1);
        assert(b.x1 == static_cast<int>(std::lround(wf)) - 1);
        assert(bmp.get_pixel(static_cast<int>(std::lround(wf)), b.y0 + content / 2) == page);
        assert(bmp.get_pixel(0, b.y1 + 1) == page);
    }

    // The same gradient declared in the longhand, from a class rule: the
    // layers travel to the span's fragments the same way, which they did not
    // before the merge carried them.
    if (top_of(20) >= 0) {
        const BitmapRenderer bmp = render(
            ".s{background-image:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:20px;font:16px monospace;color:transparent}",
            "<span class=s>host</span>");
        assert(top_of(20) >= 0);
        const float wf = text_width("host");
        const auto [r, b] = judge_ramp(bmp, "longhand grad", 0.5f * wf, 0, kW - 1, 0, kH - 1);
        assert(std::abs(r.y0 - top_of(20)) <= 1);
        assert(b.x1 == static_cast<int>(std::lround(wf)) - 1);
        assert(bmp.get_pixel(static_cast<int>(std::lround(wf)), b.y0 + content / 2) == page);
    }

    // The ramp runs across the box's words as one background: on `ab cd` with
    // the edge at 20% of the band, word 2's interior is blue, where a ramp
    // that restarted at each fragment would paint it red.
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render(
            "span{background:linear-gradient(to right,rgb(255,0,0) 20%,rgb(0,0,255) 20%);"
            "line-height:30px;font:16px monospace;color:transparent}",
            "<span>ab cd</span>");
        assert(top_of(30) >= 0);
        const float wf = text_width("ab cd");
        const auto [r, b] = judge_ramp(bmp, "multiword grad", 0.2f * wf, 0, kW - 1, 0, kH - 1);
        assert(r.x0 == 0);
        // Word 2's interior (`cd` stands at 2a + space): past the stop, blue.
        assert(bmp.get_pixel(static_cast<int>(2 * advance + space_w + advance * 0.5f), b.y0 + content / 2) == blue);
        assert(bmp.get_pixel(static_cast<int>(std::lround(wf)), b.y0 + content / 2) == page);
    }

    // A generated inline box's gradient: the `::before`'s own layers paint its
    // content area, the ramp's edge at half the band.
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render(
            "span{line-height:30px;font:16px monospace;color:transparent}"
            "span::before{content:\"gen\";display:inline;"
            "background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%)}",
            "<span></span>");
        assert(top_of(30) >= 0);
        const float wf = text_width("gen");
        const auto [r, b] = judge_ramp(bmp, "before grad", 0.5f * wf, 0, kW - 1, 0, kH - 1);
        assert(r.x0 == 0);
        assert(std::abs(r.y0 - top_of(30)) <= 1);
        assert(b.x1 == static_cast<int>(std::lround(wf)) - 1);
        assert(bmp.get_pixel(0, b.y1 + 1) == page);
        assert(bmp.get_pixel(static_cast<int>(std::lround(wf)), b.y0 + content / 2) == page);
    }

    // A span that wraps is one strip. `ab cd ef gh ij` in an 80px host breaks
    // after as many words as fit; on this face that is `ab cd ef` (77px) and
    // `gh ij` (48px), the strip 125. The strip model holds on any face where
    // the two lines both fit and the first is the longer: the ramp's edge
    // stands at half the strip — inside the first line, so red stands past the
    // first line's own middle, where a per-line ramp paints blue — and the
    // second line takes the ramp past its middle, blue to its last pixel.
    {
        const float host = 80.0f;
        int words = 0;
        while (words < 5 && (3.0f * (words + 1) - 1.0f) * advance <= host) ++words;
        // Both lines must fit, and the first must be the longer, for the
        // asserts below to be the model's.
        const bool two_lines = words >= 2 && words < 5 &&
                               (3.0f * (5 - words) - 1.0f) * advance <= host &&
                               (3.0f * words - 1.0f) * advance > (3.0f * (5 - words) - 1.0f) * advance;
        if (two_lines && top_of(20) >= 0) {
            const std::string first = words == 2 ? "ab cd" : words == 3 ? "ab cd ef" : "ab cd ef gh";
            const std::string second = words == 2 ? "ef gh ij" : words == 3 ? "gh ij" : "ij";
            const float w1 = text_width(first);
            const float w2 = text_width(second);
            const int w1p = static_cast<int>(std::lround(w1));
            const int w2p = static_cast<int>(std::lround(w2));
            const BitmapRenderer bmp = render(
                "body{width:80px}"
                "span{background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
                "line-height:20px;font:16px monospace;color:transparent}",
                "<span>ab cd ef gh ij</span>");
            const float stop = 0.5f * (w1 + w2);
            const int line2_top = 20 + top_of(20);
            // The first line: the ramp's edge at half the strip, red before it
            // (past the first line's own middle — the strip's mark), blue
            // after it, to the band's end. The window stops a row above the
            // second line's band, whose blue would otherwise widen it.
            const auto [r1, b1] = judge_ramp(bmp, "wrap line1", stop, 0, kW - 1, 0, line2_top - 1);
            assert(r1.x0 == 0);
            assert(r1.x1 >= w1p / 2); // past the line's own middle: the strip's
            assert(b1.x1 == w1p - 1);
            assert(bmp.get_pixel(w1p, r1.y0 + content / 2) == page);
            assert(bmp.get_pixel(0, r1.y1 + 1) == page);
            // The second line: the strip past its half, blue to the last
            // pixel; not one red pixel anywhere in it.
            const Box r2 = scan(bmp, red, 0, kW - 1, line2_top, kH - 1);
            const Box b2 = scan(bmp, blue, 0, kW - 1, line2_top, kH - 1);
            std::fprintf(stderr, "DBG wrap line2: red x%d..%d y%d..%d, blue x%d..%d y%d..%d\n", r2.x0, r2.x1, r2.y0, r2.y1,
                        b2.x0, b2.x1, b2.y0, b2.y1);
            assert(r2.empty);
            assert(!b2.empty);
            assert(b2.y1 - b2.y0 + 1 == content);
            assert(b2.x0 == 0);
            assert(b2.x1 == w2p - 1);
            assert(bmp.get_pixel(w2p, b2.y0 + content / 2) == page);
            assert(bmp.get_pixel(0, b2.y1 + 1) == page);
        }
    }
}
