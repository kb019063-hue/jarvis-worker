// Phase 1106, finding 1106: a generated box (`::before` or `::after`) painted
// no background picture. A `url()` image on it, its own or inherited, was
// decoded for nothing: the painter reads an element's decoded images through
// the box's node, and a generated box has none. Only the element's own box
// painted a picture.
//
// Now a generated box whose style names a `url()` layer carries its decoded
// images in its style, and the painter reads them there when the box has no
// node. A box of its own (block, inline-block, a flex or grid item, an
// absolutely positioned box) paints them as any box does. An inline generated
// box paints them over its content area (CSS 2.1 section 10.6.1: the font's
// ascent and descent, not the line box), positioned in the whole of its
// fragments on the line, and a box that wraps starts each line's picture where
// the line before it ended, as though its lines stood one after another with
// no space between.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 13 December 2026 at 800x600. Every expected
// pixel below is the browser's: on a page of 33 generated inline boxes with
// line-heights from 12px to 40px, font sizes from 10px to 32px, three font
// families and wrapping hosts, every pixel that is a flat tile or cell colour
// in both pictures is the same colour in both, on 32 of the 33 hosts, and on
// all 19 hosts of a second page of wrapping boxes. The thirty-third host, a
// 32px font at `line-height: 20px` that wraps, has its second line 1px lower
// here: the engine's line box is 21.078px high where the browser's is 20px
// (docs/tasks/990-a-line-box-with-a-tall-atomic-inline-is-taller-than-chromiums.md).
//
// A generated box that has a transform of its own is painted where the
// transform puts it, picture, colour, border and text, since Phase 1224
// (docs/tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md).
// An inline generated box is a run of text in its host's line, and a box that
// is not atomic inline-level is not transformable (CSS Transforms 1 section
// 3): a transform on it moves nothing, and its picture is painted where the
// run stands. `transform: none` is no transform, and a host's transform is
// not the box's own: the host paints its children inside it.
//
// Still open, and not asserted here: a real inline element's `url()` picture
// is not painted
// (docs/tasks/1106-a-real-inline-elements-url-picture-is-not-painted.md).
// The other gaps this suite named when it landed — an inline box's background
// colour painted over its line box, and a gradient on an inline box not
// painted at all — are mended, and asserted by Phase 1153
// (docs/tasks/1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md).
TEST(a_generated_box_paints_its_background_picture) {
    using namespace litebird;

    // The 2x2 PPM fixture of Phase 662: red green / blue white.
    const std::string uri = "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQr/AAAA/wAAAP////8=";
    constexpr int kW = 80;
    constexpr int kH = 80;
    const Color page(1, 2, 3, 255);
    const Color red(255, 0, 0, 255);
    const Color lime(0, 255, 0, 255);
    const Color blue(0, 0, 255, 255);
    const Color white(255, 255, 255, 255);
    // tile(u, v): the fixture's pixel in column u, row v.
    auto tile = [&](int u, int v) { return (v & 1) ? ((u & 1) ? white : blue) : ((u & 1) ? lime : red); };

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
    // Every pixel of the rectangle (x, y, w, h) is the fixture's, for a picture
    // whose origin is the point (origin_x, origin_y).
    auto tiled = [&](const BitmapRenderer& bmp, int x, int y, int w, int h, int origin_x, int origin_y) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                if (!(bmp.get_pixel(x + i, y + j) == tile(x + i - origin_x, y + j - origin_y))) return false;
        return true;
    };
    // The generated boxes carry the text "x" or more, in a transparent colour
    // so that a glyph never stands on a tile the test reads.
    const std::string host = ".h{background:rgb(1,2,3);width:60px;height:60px;margin:0;color:transparent}";
    const std::string inline_text = ".h{font:16px/20px monospace;color:transparent}";

    // A block-level `::before` with a picture of its own: the box's own origin.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri + ")}",
            "<div class=h></div>");
        assert(tiled(bmp, 0, 0, 20, 10, 0, 0));
        assert(bmp.get_pixel(20, 0) == page);
        assert(bmp.get_pixel(0, 10) == page);
    }

    // An `::after` that inherits the host's background: it paints the host's
    // picture from its own origin, over the host's own picture beneath it. The
    // host's padding stands the box 5px down, so the two pictures are out of
    // phase where they overlap.
    {
        const BitmapRenderer bmp = render(
            ".h{background:url(" + uri + ") rgb(1,2,3);width:40px;height:30px;padding-top:5px;color:transparent}"
            ".h::after{content:\"x\";display:block;width:10px;height:6px;background:inherit}",
            "<div class=h></div>");
        assert(tiled(bmp, 10, 0, 30, 11, 0, 0)); // the host's picture, through its node
        assert(tiled(bmp, 0, 5, 10, 6, 0, 5));   // the generated box's, from (0, 5)
        assert(bmp.get_pixel(0, 5) == red);      // not the host's phase, which is blue there
        assert(tiled(bmp, 0, 11, 40, 24, 0, 0)); // the host's again, below the generated box
    }

    // Two layers on a generated block box, each its own tile: the first at the
    // box's origin and the second 4px in and 2px down, as an element's two
    // layers are painted.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:8px;height:4px;"
                   "background-image:url(" + uri + "),url(" + uri + ");"
                   "background-repeat:no-repeat,no-repeat;background-position:0 0,4px 2px}",
            "<div class=h></div>");
        assert(tiled(bmp, 0, 0, 2, 2, 0, 0));
        assert(tiled(bmp, 4, 2, 2, 2, 4, 2));
        assert(bmp.get_pixel(3, 0) == page);
        assert(bmp.get_pixel(0, 3) == page);
        assert(bmp.get_pixel(7, 0) == page);
    }

    // An atomic inline: one tile at the box's centre, and nothing round it.
    {
        const BitmapRenderer bmp = render(
            host + inline_text +
                ".h::before{content:\"x\";display:inline-block;width:30px;height:20px;"
                "background:url(" + uri + ") no-repeat 50% 50%}",
            "<div class=h></div>");
        assert(tiled(bmp, 14, 9, 2, 2, 14, 9));
        assert(bmp.get_pixel(13, 9) == page);
        assert(bmp.get_pixel(16, 9) == page);
        assert(bmp.get_pixel(14, 8) == page);
        assert(bmp.get_pixel(14, 11) == page);
    }

    // A flex item: the textless generated box is blockified into an item of
    // its own, which paints its picture as a box.
    {
        const BitmapRenderer bmp = render(
            host + inline_text + ".h{display:flex}.h::before{content:\"x\";background:url(" + uri + ")}",
            "<div class=h></div>");
        const int w = static_cast<int>(std::lround(
            FontRenderer::instance().measure_text("x", 16.0f, 400, "monospace", false, true)));
        assert(tiled(bmp, 0, 0, w, 2, 0, 0));
        assert(bmp.get_pixel(w, 0) == page);
    }

    // A real element's picture is still read through its node.
    {
        const BitmapRenderer bmp = render("", "<div style=\"width:20px;height:10px;background:url(" + uri + ")\"></div>");
        assert(tiled(bmp, 0, 0, 20, 10, 0, 0));
    }

    // A generated box with no `url()` layer paints no picture.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:rgb(9,9,9)}",
            "<div class=h></div>");
        assert(bmp.get_pixel(0, 0) == Color(9, 9, 9, 255));
        assert(bmp.get_pixel(19, 9) == Color(9, 9, 9, 255));
    }

    // A generated box that has a transform of its own is painted where the
    // transform puts it, picture and colour together (Phase 1224). Before
    // that the box stood where it would without one and painted no picture.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;"
                   "background:url(" + uri + ") rgb(9,9,9);transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 10, 8, 20, 10, 10, 8));
        assert(bmp.get_pixel(0, 0) == page);
        assert(bmp.get_pixel(9, 8) == page);
        assert(bmp.get_pixel(10, 7) == page);
        assert(bmp.get_pixel(30, 8) == page);
        assert(bmp.get_pixel(10, 18) == page);
    }

    // `transform: none` is no transform: the picture is painted.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri +
                   ");transform:none}",
            "<div class=h></div>");
        assert(tiled(bmp, 0, 0, 20, 10, 0, 0));
    }

    // A host that has a transform is not a generated box that has one: the box
    // stands inside the host's transform, and paints its picture there.
    {
        const BitmapRenderer bmp = render(
            host + ".h{transform:translate(5px,5px)}"
                   ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri + ")}",
            "<div class=h></div>");
        assert(tiled(bmp, 5, 5, 20, 10, 5, 5));
        assert(bmp.get_pixel(0, 0) == page);
    }

    // A document with a `<base href>`: a generated box's `url()` is resolved
    // against the document's base, which the build asks the document for once
    // and every generated box of the build reads. A relative URL that resolves
    // to nothing paints nothing; the `data:` picture beside it is painted.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(pic.png)}"
                   ".g::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri + ")}",
            "<base href=\"data:text/plain,x\"><div class=h></div><div class=\"h g\"></div>");
        assert(bmp.get_pixel(0, 0) == page);
        assert(bmp.get_pixel(19, 9) == page);
        assert(tiled(bmp, 0, 60, 20, 10, 0, 60));
    }

    // An inline generated box: its content area, which the browser measures in
    // whole pixels, half the leading above the text and half below.
    FontRenderer& fonts = FontRenderer::instance();
    const auto [ascent, descent] = fonts.em_ascent_descent(16.0f, 400, "monospace", false, 5);
    const int content = static_cast<int>(std::lround(ascent)) + static_cast<int>(std::lround(descent));
    const float word = fonts.measure_text("ab", 16.0f, 400, "monospace", false, true);
    const float gap = fonts.measure_text(" ", 16.0f, 400, "monospace", false, true);
    const int one_word = static_cast<int>(std::lround(word));
    const int two_words = static_cast<int>(std::lround(2 * word + gap));
    auto top_of = [&](int line_height) { return static_cast<int>(std::floor((line_height - content) / 2.0f)); };
    {
        const BitmapRenderer bmp = render(
            host + inline_text + ".h::before{content:\"ab cd\";display:inline;background:url(" + uri + ")}",
            "<div class=h></div>");
        const int top = top_of(20);
        assert(tiled(bmp, 0, top, two_words, content, 0, top));
        assert(bmp.get_pixel(two_words, top) == page);
        assert(bmp.get_pixel(0, top + content) == page);
    }
    {
        // An inline generated box that has a transform: the run is not
        // transformable (CSS Transforms 1 section 3), so the picture is
        // painted over the run's content area where the run stands, as it is
        // for a run that has none, and nothing is painted where the transform
        // would put a box of its own.
        const BitmapRenderer bmp = render(
            host + inline_text +
                ".h::before{content:\"ab\";display:inline;background:url(" + uri +
                ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        const int top = top_of(20);
        assert(tiled(bmp, 0, top, one_word, content, 0, top));
        assert(bmp.get_pixel(one_word, top) == page);
        assert(bmp.get_pixel(0, top + content) == page);
        assert(bmp.get_pixel(10, top + 8 + content) == page);
    }
    {
        // A line box of 30px: the picture is the content area, and stands in
        // the middle of the line.
        const BitmapRenderer bmp = render(
            host + ".h{font:16px/30px monospace;color:transparent}"
                   ".h::before{content:\"ab cd\";display:inline;background:url(" + uri + ")}",
            "<div class=h></div>");
        const int top = top_of(30);
        assert(top > 0);
        assert(tiled(bmp, 0, top, two_words, content, 0, top));
        assert(bmp.get_pixel(0, 0) == page);
        assert(bmp.get_pixel(0, top - 1) == page);
        assert(bmp.get_pixel(0, top + content) == page);
        assert(bmp.get_pixel(0, 29) == page);
    }
    {
        // `no-repeat 3px 2px`: one tile, three pixels in and two down.
        const BitmapRenderer bmp = render(
            host + inline_text +
                ".h::before{content:\"ab cd\";display:inline;background:url(" + uri + ") no-repeat 3px 2px}",
            "<div class=h></div>");
        const int top = top_of(20);
        assert(tiled(bmp, 3, top + 2, 2, 2, 3, top + 2));
        assert(bmp.get_pixel(0, top) == page);
        assert(bmp.get_pixel(3, top) == page);
        assert(bmp.get_pixel(5, top + 2) == page);
    }
    {
        // After the host's own text: the picture starts at the fragment's left
        // edge, rounded to a whole pixel (9.64px is painted from 10).
        const BitmapRenderer bmp = render(
            host + inline_text + ".h::after{content:\"ab\";display:inline;background:url(" + uri + ")}",
            "<div class=h>x</div>");
        const float x_width = fonts.measure_text("x", 16.0f, 400, "monospace", false, true);
        const int left = static_cast<int>(std::lround(x_width));
        const int width = static_cast<int>(std::lround(x_width + word)) - left;
        const int top = top_of(20);
        assert(tiled(bmp, left, top, width, content, left, top));
        assert(bmp.get_pixel(left - 1, top) == page);
    }
    {
        // A box that wraps: the second line's picture is the first line's
        // carried on by the first line's width, as though the two stood one
        // after another with no space between.
        const BitmapRenderer bmp = render(
            host + inline_text + ".h{width:20px}"
                   ".h::before{content:\"aa bb\";display:inline;background:url(" + uri + ")}",
            "<div class=h></div>");
        const int top = top_of(20);
        const int one = static_cast<int>(std::lround(fonts.measure_text("aa", 16.0f, 400, "monospace", false, true)));
        assert(tiled(bmp, 0, top, one, content, 0, top));
        assert(tiled(bmp, 0, 20 + top, one, content, -one, 20 + top));
        // The shift is real: an unshifted second line would show tile(0, 0) at
        // x = 0 and tile(1, 0) at x = 1.
        assert(!(bmp.get_pixel(0, 20 + top) == tile(0, 0)) || !(bmp.get_pixel(1, 20 + top) == tile(1, 0)));
        assert(bmp.get_pixel(one, 20 + top) == page);
    }
}
