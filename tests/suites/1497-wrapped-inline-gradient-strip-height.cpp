// Phase 1497, finding 1497: a wrapped inline box's gradient strip has a
// width carried across its lines, but not a height carried down them. The
// ramp rectangle uses the whole stacked width and the current line's
// content-band height. Chromium 158 paints a vertical 50% hard stop again on
// each line, and an angled ramp through that same band; it does not use the
// sum of the lines' heights. Generated inline boxes use the same strip, and
// their own painter must not overwrite it with a per-line ramp.
TEST(wrapped_inline_gradient_strip_height) {
    using namespace litebird;

    constexpr int kW = 200;
    constexpr int kH = 100;
    const Color page(255, 255, 255, 255);
    const Color red(255, 0, 0, 255);
    const Color blue(0, 0, 255, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse(
            "<!doctype html><style>html,body{margin:0;background:rgb(255,255,255)}" + css +
            "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };

    FontRenderer& fonts = FontRenderer::instance();
    const auto [ascent, descent] = fonts.em_ascent_descent(16.0f, 400, "monospace", false, 5);
    const int content = static_cast<int>(std::lround(ascent)) +
                        static_cast<int>(std::lround(descent));
    const int top = static_cast<int>(std::floor((20.0f - content) / 2.0f));
    auto text_width = [&](const std::string& text) {
        return fonts.measure_text(text, 16.0f, 400, "monospace", false, true);
    };
    const int first_width = static_cast<int>(std::lround(text_width("ab cd ef")));
    const int second_width = static_cast<int>(std::lround(text_width("gh ij")));
    const int strip_width = first_width + second_width;
    const int second_top = 20 + top;

    struct Box {
        int x0, x1, y0, y1;
        bool empty;
    };
    auto scan = [&](const BitmapRenderer& bmp, const Color& color, int x0, int x1, int y0, int y1) {
        Box box{x1 + 1, x0 - 1, y1 + 1, y0 - 1, true};
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (bmp.get_pixel(x, y) == color) {
                    box.x0 = std::min(box.x0, x);
                    box.x1 = std::max(box.x1, x);
                    box.y0 = std::min(box.y0, y);
                    box.y1 = std::max(box.y1, y);
                    box.empty = false;
                }
        return box;
    };

    // A vertical hard stop is resolved in each fragment's own content area.
    // Check every row across the band, not just its bounding box: the old
    // float projection made the boundary depend on x at cardinal angles.
    auto judge_vertical = [&](const BitmapRenderer& bmp, int line_top, int width, int window_bottom) {
        const Box r = scan(bmp, red, 0, width - 1, line_top, window_bottom);
        const Box b = scan(bmp, blue, 0, width - 1, line_top, window_bottom);
        assert(!r.empty && !b.empty);
        const int band_top = std::min(r.y0, b.y0);
        const int band_bottom = std::max(r.y1, b.y1);
        assert(band_bottom - band_top + 1 == content);
        assert(r.x0 == 0 && b.x0 == 0);
        assert(r.x1 == width - 1 && b.x1 == width - 1);
        const int split = band_top + content / 2;
        assert(r.y0 == band_top && r.y1 == split - 1);
        assert(b.y0 == split && b.y1 == band_bottom);
        for (int y = band_top; y <= band_bottom; ++y)
            for (int x = 0; x < width; ++x)
                assert(bmp.get_pixel(x, y) == (y < split ? red : blue));
    };

    // For 45deg, the second line is beyond the carried ramp's half and is
    // blue throughout. On the first row, the strip's diagonal edge is to the
    // right of a per-line ramp's edge; the midpoint between those edges must
    // still be red. The second-line condition is guarded by the line widths
    // because a host with unusually wide second-line text need not have it.
    auto judge_angled = [&](const BitmapRenderer& bmp) {
        const Box r2 = scan(bmp, red, 0, second_width - 1, second_top, second_top + content + 2);
        const Box b2 = scan(bmp, blue, 0, second_width - 1, second_top, second_top + content + 2);
        if (first_width - second_width >= content) {
            assert(r2.empty);
            assert(!b2.empty);
            assert(b2.x0 == 0 && b2.x1 == second_width - 1);
            assert(b2.y1 - b2.y0 + 1 == content);
        }
        const int line_edge = static_cast<int>(std::ceil(first_width * 0.5 - content * 0.5));
        const int strip_edge = static_cast<int>(std::ceil(strip_width * 0.5 - content * 0.5));
        const int x = (line_edge + strip_edge) / 2;
        if (x > line_edge && x < strip_edge && x < first_width) {
            const Box first = scan(bmp, red, 0, first_width - 1, top, top + content + 2);
            assert(!first.empty);
            const int band_top = first.y0;
            assert(bmp.get_pixel(x, band_top) == red);
            assert(bmp.get_pixel(strip_edge, band_top) == blue);
        }
    };

    if (content <= 0 || top < 0 || second_top + content > kH ||
        first_width <= 0 || second_width <= 0 || strip_width >= kW)
        return;

    const std::string real_css =
        "body{width:200px}span{font:16px/20px monospace;color:transparent;"
        "background:linear-gradient(%s,rgb(255,0,0) 50%,rgb(0,0,255) 50%)}";
    const std::string real_body = "<span>ab cd ef<br>gh ij</span>";
    auto real = [&](const char* angle) {
        std::string css = real_css;
        const std::string marker = "%s";
        css.replace(css.find(marker), marker.size(), angle);
        return render(css, real_body);
    };

    // A real inline box: vertical restarts per line, while 45deg carries the
    // strip across the break. The 315deg samples are mathematically on the
    // hard stop and therefore take the later (blue) stop.
    {
        const BitmapRenderer bmp = real("to bottom");
        judge_vertical(bmp, top, first_width, second_top - 1);
        judge_vertical(bmp, second_top, second_width, kH - 1);
    }
    {
        const BitmapRenderer bmp = real("45deg");
        judge_angled(bmp);
    }
    {
        const BitmapRenderer bmp = real("315deg");
        const double boundary = strip_width * 0.5 + content * 0.5 - 1.0;
        const int x = static_cast<int>(std::lround(boundary));
        if (std::abs(boundary - x) < 0.0001 && x > 0 && x < first_width) {
            const Box first = scan(bmp, red, 0, first_width - 1, top, top + content + 2);
            assert(!first.empty);
            const int band_top = first.y0;
            assert(bmp.get_pixel(x, band_top) == blue);
            assert(bmp.get_pixel(x - 1, band_top + 1) == blue);
        }
    }

    // A generated inline box has the same two-line strip. Its gradient is
    // painted by the generated-box painter, not a second per-line ramp over
    // the real-fragment painter's result.
    const std::string generated_css =
        "body{width:200px}span{font:16px/20px monospace;color:transparent;white-space:pre-line}"
        "span::before{content:\"ab cd ef\\A gh ij\";display:inline;"
        "background:linear-gradient(%s,rgb(255,0,0) 50%,rgb(0,0,255) 50%)}";
    auto generated = [&](const char* angle) {
        std::string css = generated_css;
        const std::string marker = "%s";
        css.replace(css.find(marker), marker.size(), angle);
        return render(css, "<span></span>");
    };
    {
        const BitmapRenderer bmp = generated("to bottom");
        judge_vertical(bmp, top, first_width, second_top - 1);
        judge_vertical(bmp, second_top, second_width, kH - 1);
    }
    {
        const BitmapRenderer bmp = generated("45deg");
        judge_angled(bmp);
    }
}
