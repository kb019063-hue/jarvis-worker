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
// strip, clipped to the band that line's fragments merge into. Chromium 158
// puts the red|blue edge of `linear-gradient(to right, rgb(255,0,0) 50%,
// rgb(0,0,255) 50%)` on `ab cd ef / gh ij` (16px monospace, 80px host) at
// x 62.5 — half of 77+48, six pixels before the first line's end — and paints
// the second line blue from edge to edge. A generated inline box's gradient
// layers paint the same way, over the band its pictures' runs merge into,
// carried across the box's earlier lines like the pictures are.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 16 December 2026 at 800x600. Every expected
// pixel below is the browser's: on trial pages holding these cells — the four
// line-heights of the colour band, a span's gradient, a `::before`'s gradient,
// a wrapped span's strip, a multi-word span, and a longhand
// `background-image` from a class rule — every pixel that is a flat tile or
// cell colour in the browser's picture is the same colour here, and the
// engine-wide render diff over the 78 conformance pages shows no loss.
//
// Still open, and not asserted here: a real inline element's `url()` picture
// is not painted
// (docs/tasks/1106-a-real-inline-elements-url-picture-is-not-painted.md);
// `repeating-linear-gradient` rasterizes no gradient pixels anywhere, on plain
// blocks as well, so a repeating layer on an inline box paints none either.
// The height of a wrapped strip's ramp is untested: the cells below are
// horizontal, and where a vertical or angled ramp stands on a wrapped box is
// a question for a trial of its own.
TEST(an_inline_boxs_background_colour_is_its_content_area_and_its_gradient_paints) {
    using namespace litebird;

    constexpr int kW = 100;
    constexpr int kH = 50;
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
    // The band is the content area: `round(ascent) + round(descent)` rows of a
    // 16px monospace face, the text's own width across, and the page around it.
    auto band = [&](const BitmapRenderer& bmp, const Color& color, int x0, int x1, int y0, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (!(bmp.get_pixel(x, y) == color)) return false;
        return true;
    };

    // The own colour over the content area, at every line-height the task's
    // table holds. `host` is 4x9.625px = 38.5 wide, so the band runs x0..38.
    // 16px and 20px: the content area is 19 rows and the leading halves meet
    // the line box's top — rows 0..18. 30px: 5.5px of half-leading stands the
    // band at rows 5..23. 40px: rows 10..28.
    {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:16px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(band(bmp, green, 0, 38, 0, 18));
        assert(bmp.get_pixel(39, 10) == page);
        assert(bmp.get_pixel(45, 10) == page);
        assert(bmp.get_pixel(0, 19) == page);
    }
    {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:20px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(band(bmp, green, 0, 38, 0, 18));
        assert(bmp.get_pixel(39, 10) == page);
        assert(bmp.get_pixel(0, 19) == page);
    }
    {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:30px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(band(bmp, green, 0, 38, 5, 23));
        assert(bmp.get_pixel(0, 4) == page);
        assert(bmp.get_pixel(0, 24) == page);
        assert(bmp.get_pixel(45, 10) == page);
    }
    {
        const BitmapRenderer bmp = render("span{background:rgb(0,128,0);line-height:40px;font:16px monospace;color:transparent}",
                                          "<span>host</span>");
        assert(band(bmp, green, 0, 38, 10, 28));
        assert(bmp.get_pixel(0, 9) == page);
        assert(bmp.get_pixel(0, 29) == page);
        assert(bmp.get_pixel(45, 10) == page);
    }

    // A gradient on a span, declared in the shorthand: the band is the same
    // content area, and the ramp's hard edge stands at half the band — x19,
    // half of 38.5 — red before it, blue after it, on rows 5..23.
    {
        const BitmapRenderer bmp = render(
            "span{background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:30px;font:16px monospace;color:transparent}",
            "<span>host</span>");
        assert(band(bmp, red, 0, 18, 5, 23));
        assert(band(bmp, blue, 19, 38, 5, 23));
        assert(bmp.get_pixel(0, 4) == page);
        assert(bmp.get_pixel(0, 24) == page);
        assert(bmp.get_pixel(39, 10) == page);
    }

    // The same gradient declared in the longhand, from a class rule: the
    // layers travel to the span's fragments the same way, which they did not
    // before the merge carried them.
    {
        const BitmapRenderer bmp = render(
            ".s{background-image:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:20px;font:16px monospace;color:transparent}",
            "<span class=s>host</span>");
        assert(band(bmp, red, 0, 18, 0, 18));
        assert(band(bmp, blue, 19, 38, 0, 18));
        assert(bmp.get_pixel(0, 19) == page);
        assert(bmp.get_pixel(39, 10) == page);
    }

    // The ramp runs across the box's words as one background: on `ab cd` with
    // the edge at 20% (x10 of 48.125), word 2's interior is blue — a ramp that
    // restarted at each fragment would paint it red.
    {
        const BitmapRenderer bmp = render(
            "span{background:linear-gradient(to right,rgb(255,0,0) 20%,rgb(0,0,255) 20%);"
            "line-height:30px;font:16px monospace;color:transparent}",
            "<span>ab cd</span>");
        assert(band(bmp, red, 0, 9, 5, 23));
        assert(band(bmp, blue, 10, 47, 5, 23));
        assert(bmp.get_pixel(30, 10) == blue);
        assert(bmp.get_pixel(0, 4) == page);
        assert(bmp.get_pixel(48, 10) == page);
    }

    // A generated inline box's gradient: the `::before`'s own layers paint its
    // content area, `gen` being 3x9.625px = 28.875 wide, the edge at x15.
    {
        const BitmapRenderer bmp = render(
            "span{line-height:30px;font:16px monospace;color:transparent}"
            "span::before{content:\"gen\";display:inline;"
            "background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%)}",
            "<span></span>");
        assert(band(bmp, red, 0, 14, 5, 23));
        assert(band(bmp, blue, 15, 28, 5, 23));
        assert(bmp.get_pixel(0, 4) == page);
        assert(bmp.get_pixel(0, 24) == page);
        assert(bmp.get_pixel(29, 10) == page);
    }

    // A span that wraps is one strip: `ab cd ef / gh ij` in an 80px host, the
    // first line 77 wide, the second 48. The ramp's edge stands at half of
    // 77+48 = x62.5 — inside the first line, six pixels before its end — and
    // the second line takes the ramp past its middle, blue from edge to edge.
    {
        const BitmapRenderer bmp = render(
            "body{width:80px}"
            "span{background:linear-gradient(to right,rgb(255,0,0) 50%,rgb(0,0,255) 50%);"
            "line-height:20px;font:16px monospace;color:transparent}",
            "<span>ab cd ef gh ij</span>");
        assert(band(bmp, red, 0, 62, 0, 18));
        assert(band(bmp, blue, 63, 76, 0, 18));
        assert(bmp.get_pixel(77, 10) == page);
        assert(bmp.get_pixel(0, 19) == page);
        assert(band(bmp, blue, 0, 47, 20, 38));
        assert(bmp.get_pixel(48, 28) == page);
        assert(bmp.get_pixel(0, 39) == page);
    }
}
