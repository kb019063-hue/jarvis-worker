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
// below hold the strip model on any face: the red pixel a per-line ramp paints
// blue (half the first line plus one, which the strip's half is past) and the
// second line's band, blue to its last pixel under the strip and red before
// its middle under a per-line ramp.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 16 December 2026 at 800x600. Every expected
// pixel below is the browser's on that trial, and every position is computed
// from the engine's own metrics (`FontRenderer::instance()`, as suite 1106's
// does), so the suite holds whatever face `monospace` resolves to: the band's
// rows are the content area's, its width is the text's own rounded width, and
// the ramp's stops are read a stop's margin away from the edge. The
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
    // Every pixel of the rectangle (x0..x1, y0..y1) is `color`.
    auto band = [&](const BitmapRenderer& bmp, const Color& color, int x0, int x1, int y0, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (!(bmp.get_pixel(x, y) == color)) return false;
        return true;
    };

    // The metrics the painter itself uses: `inline_content_area` asks the same
    // two numbers of the same face, and the fragments' widths are
    // `measure_text`'s, rounded to a whole pixel where they are painted.
    FontRenderer& fonts = FontRenderer::instance();
    const auto [ascent, descent] = fonts.em_ascent_descent(16.0f, 400, "monospace", false, 5);
    const int content = static_cast<int>(std::lround(ascent)) + static_cast<int>(std::lround(descent));
    const float advance = fonts.measure_text("a", 16.0f, 400, "monospace", false, true);
    auto top_of = [&](int line_height) { return static_cast<int>(std::floor((line_height - content) / 2.0f)); };
    // The band of `text` on a line whose box starts at page y0 with line-height
    // `lh`: the content area's rows, the text's own width across. Guarded by
    // `top_of(lh) >= 0`: a line-height smaller than the content area holds the
    // band by the line box's own placement, which this suite does not redo.
    auto text_band = [&](const BitmapRenderer& bmp, const Color& color, const std::string& text, int lh, int y0) {
        const int top = y0 + top_of(lh);
        if (top < y0) return false;
        const int w = static_cast<int>(std::lround(fonts.measure_text(text, 16.0f, 400, "monospace", false, true)));
        if (!band(bmp, color, 0, w - 1, top, top + content - 1)) return false;
        return bmp.get_pixel(w, top + content / 2) == page;
    };

    // The own colour over the content area, at three line-heights of the task's
    // table: half the leading stands the band `top_of` rows below the line
    // box's top, `content` rows tall, the text's own width across — 19 rows of
    // a 16px face here, at rows 0 (20px), 5 (30px) and 10 (40px), 39 pixels
    // wide for `host`.
    if (top_of(20) >= 0) {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:20px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(text_band(bmp, green, "host", 20, 0));
        assert(bmp.get_pixel(45, top_of(20)) == page);
    }
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:30px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(text_band(bmp, green, "host", 30, 0));
        assert(bmp.get_pixel(0, top_of(30) - 1) == page);
        assert(bmp.get_pixel(0, top_of(30) + content) == page);
        assert(bmp.get_pixel(45, top_of(30) + content / 2) == page);
    }
    if (top_of(40) >= 0) {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:40px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(text_band(bmp, green, "host", 40, 0));
        assert(bmp.get_pixel(0, top_of(40) - 1) == page);
        assert(bmp.get_pixel(0, top_of(40) + content) == page);
    }

    // A gradient on a span, declared in the shorthand: the band is the same
    // content area, and the ramp's hard edge stands at half the band — red
    // before it, blue after it. The stops are read a whole margin away from
    // the edge, so the assert holds the stop's position, not one pixel's
    // rounding.
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render(
            "span{background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:30px;font:16px monospace;color:transparent}",
            "<span>host</span>");
        const int top = top_of(30);
        const int w = static_cast<int>(std::lround(fonts.measure_text("host", 16.0f, 400, "monospace", false, true)));
        assert(top >= 0);
        assert(band(bmp, red, w / 4, w / 2 - 2, top, top + content - 1));
        assert(band(bmp, blue, w / 2 + 2, w - 1, top, top + content - 1));
        assert(bmp.get_pixel(0, top - 1) == page);
        assert(bmp.get_pixel(0, top + content) == page);
        assert(bmp.get_pixel(w, top + content / 2) == page);
    }

    // The same gradient declared in the longhand, from a class rule: the
    // layers travel to the span's fragments the same way, which they did not
    // before the merge carried them.
    if (top_of(20) >= 0) {
        const BitmapRenderer bmp = render(
            ".s{background-image:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:20px;font:16px monospace;color:transparent}",
            "<span class=s>host</span>");
        const int top = top_of(20);
        const int w = static_cast<int>(std::lround(fonts.measure_text("host", 16.0f, 400, "monospace", false, true)));
        assert(top >= 0);
        assert(band(bmp, red, w / 4, w / 2 - 2, top, top + content - 1));
        assert(band(bmp, blue, w / 2 + 2, w - 1, top, top + content - 1));
        assert(bmp.get_pixel(w, top + content / 2) == page);
        assert(bmp.get_pixel(0, top + content) == page);
    }

    // The ramp runs across the box's words as one background: on `ab cd` with
    // the edge at 20% of the band — the boundary inside the first space —
    // word 2's interior is blue, where a ramp that restarted at each fragment
    // would paint it red.
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render(
            "span{background:linear-gradient(to right,rgb(255,0,0) 20%,rgb(0,0,255) 20%);"
            "line-height:30px;font:16px monospace;color:transparent}",
            "<span>ab cd</span>");
        const int top = top_of(30);
        const float wf = fonts.measure_text("ab cd", 16.0f, 400, "monospace", false, true);
        const int w = static_cast<int>(std::lround(wf));
        const float stop = 0.2f * wf; // the edge stands 20% along the band
        const float space_w = fonts.measure_text(" ", 16.0f, 400, "monospace", false, true);
        assert(top >= 0);
        assert(band(bmp, red, 0, static_cast<int>(stop - 2.0f), top, top + content - 1));
        assert(band(bmp, blue, static_cast<int>(stop + 2.0f), w - 1, top, top + content - 1));
        // Word 2's interior (`cd` stands at 2a + space): past the stop, blue.
        assert(bmp.get_pixel(static_cast<int>(2 * advance + space_w + advance * 0.5f), top + content / 2) == blue);
        assert(bmp.get_pixel(w, top + content / 2) == page);
    }

    // A generated inline box's gradient: the `::before`'s own layers paint its
    // content area, the ramp's edge at half the band.
    if (top_of(30) >= 0) {
        const BitmapRenderer bmp = render(
            "span{line-height:30px;font:16px monospace;color:transparent}"
            "span::before{content:\"gen\";display:inline;"
            "background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%)}",
            "<span></span>");
        const int top = top_of(30);
        const int w = static_cast<int>(std::lround(fonts.measure_text("gen", 16.0f, 400, "monospace", false, true)));
        assert(top >= 0);
        assert(band(bmp, red, w / 4, w / 2 - 2, top, top + content - 1));
        assert(band(bmp, blue, w / 2 + 2, w - 1, top, top + content - 1));
        assert(bmp.get_pixel(0, top - 1) == page);
        assert(bmp.get_pixel(0, top + content) == page);
        assert(bmp.get_pixel(w, top + content / 2) == page);
    }

    // A span that wraps is one strip. `ab cd ef gh ij` in an 80px host breaks
    // after as many words as fit; on this face that is `ab cd ef` (77px) and
    // `gh ij` (48px), the strip 125. The strip model holds on any face where
    // the two lines both fit and the first is the longer: the ramp's edge
    // stands at half the strip — inside the first line, so the first line's
    // own middle-plus-one is red where a per-line ramp paints it blue — and
    // the second line takes the ramp past its middle, blue to its last pixel.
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
            const float w1 = fonts.measure_text(first, 16.0f, 400, "monospace", false, true);
            const float w2 = fonts.measure_text(second, 16.0f, 400, "monospace", false, true);
            const int w1p = static_cast<int>(std::lround(w1));
            const int w2p = static_cast<int>(std::lround(w2));
            const int top = top_of(20);
            const int mid1 = top + content / 2;
            const int mid2 = 20 + top + content / 2;
            const BitmapRenderer bmp = render(
                "body{width:80px}"
                "span{background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
                "line-height:20px;font:16px monospace;color:transparent}",
                "<span>ab cd ef gh ij</span>");
            // The first line: red at its left and past its own middle (the
            // strip's half is not reached), blue after the strip's half, to
            // the band's end.
            assert(band(bmp, red, 1, w1p / 2 + 1, top, top + content - 1));
            assert(band(bmp, blue, static_cast<int>(w1 + w2) / 2 + 3, w1p - 1, top, top + content - 1));
            assert(bmp.get_pixel(w1p, mid1) == page);
            assert(bmp.get_pixel(0, top + content) == page);
            // The second line: the strip past its half, blue to the last pixel.
            assert(band(bmp, blue, 0, w2p - 1, 20 + top, 20 + top + content - 1));
            assert(bmp.get_pixel(w2p, mid2) == page);
            assert(bmp.get_pixel(0, 20 + top + content) == page);
        }
    }
}
