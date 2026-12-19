// Phase 1224, finding 1224: a generated box that had a transform of its own
// painted no picture, and its colour, border and text where the box would
// stand without the transform. The pseudo-element's cascade stored the
// declared `transform` and never parsed it into `transform_matrix`, as an
// element's cascade does, so the painter found the identity matrix on every
// generated box and Phase 1106's picture was left out of a box that had one,
// because it would have stood where the box did not
// (docs/tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md).
//
// Now the cascade parses it, and a box of its own -- block, atomic inline, a
// flex item, a float, an absolutely positioned box -- is painted where the
// transform puts it: the picture, the colour, the border and the text.
//
// The oracle is Chromium 158.0.0 for the first cell: a 40x24 box 6px in, with
// `transform: translate(10px, 8px)`, paints its picture from (16, 14) to
// (55, 37), which the landing session measured on 13 December 2026. The other
// cells are the same rule read out: a transform moves what the box paints and
// not where the box is laid out, a host's transform is not the box's own, and
// a transform makes a stacking context of the box (CSS Transforms 1 section
// 3), which paints above a later in-flow block as any transformed box does
// (Phase 135).
//
// An inline generated box is a run of text in its host's line, and a box that
// is not atomic inline-level is not transformable (CSS Transforms 1 section
// 3): a transform on it moves nothing, and the run's picture is painted where
// the run stands, as a real inline element's is. The last cell asserts it.
//
// Still open, and not asserted here: the engine takes no notice of
// `transform-origin`, for a generated box as for an element.
TEST(a_generated_box_that_has_a_transform_is_painted_where_the_transform_puts_it) {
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
    const Color ink(9, 9, 9, 255);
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
    // Every pixel of the rectangle is `c`; and one of them is not.
    auto all_equal = [&](const BitmapRenderer& bmp, int x, int y, int w, int h, const Color& c) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                if (!(bmp.get_pixel(x + i, y + j) == c)) return false;
        return true;
    };
    auto any_differs = [&](const BitmapRenderer& bmp, int x, int y, int w, int h, const Color& c) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                if (!(bmp.get_pixel(x + i, y + j) == c)) return true;
        return false;
    };
    // The generated boxes carry the text "x" or more, in a transparent colour
    // where a glyph would stand on a tile the test reads.
    const std::string host = ".h{background:rgb(1,2,3);width:60px;height:60px;margin:0;color:transparent}";
    const std::string inline_text = ".h{font:16px/20px monospace;color:transparent}";

    // The row's cell: a 40x24 box 6px in, moved by (10, 8). Chromium 158
    // paints the picture from (16, 14) to (55, 37); nothing is painted where
    // the box would stand without the transform.
    {
        const BitmapRenderer bmp = render(
            ".h{margin:6px;width:62px;height:44px}"
            ".h::before{content:\"\";display:block;width:40px;height:24px;background:url(" + uri +
            ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 16, 14, 40, 24, 16, 14));
        // Where the box would stand without the transform, the part the moved box does not
        // cover: the ten columns left of it, and the eight rows above it.
        assert(all_equal(bmp, 6, 6, 10, 24, page));
        assert(all_equal(bmp, 6, 6, 40, 8, page));
        assert(bmp.get_pixel(15, 14) == page);
        assert(bmp.get_pixel(56, 14) == page);
        assert(bmp.get_pixel(16, 13) == page);
        assert(bmp.get_pixel(16, 38) == page);
    }

    // The colour, the border and the text move with the box. The border box is
    // 24x14 at (10, 8), its content area (12, 10)-(31, 19).
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:rgb(9,9,9);"
                   "border:2px solid rgb(0,0,255);color:rgb(255,255,0);font:16px/20px monospace;"
                   "transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(bmp.get_pixel(10, 8) == blue);
        assert(bmp.get_pixel(11, 9) == blue);
        assert(bmp.get_pixel(33, 21) == blue);
        assert(bmp.get_pixel(30, 12) == ink);
        assert(any_differs(bmp, 12, 10, 20, 10, ink)); // the glyph, in the moved box
        // Where the box would stand without the transform, the part the moved box does not
        // cover: the ten columns left of it and the eight rows above it, of its border box
        // and of its content area.
        assert(all_equal(bmp, 0, 0, 10, 14, page));
        assert(all_equal(bmp, 0, 0, 24, 8, page));
        assert(all_equal(bmp, 2, 2, 8, 10, page));
        assert(all_equal(bmp, 2, 2, 20, 6, page));
    }

    // `none`, the CSS-wide keywords and a list that moves nothing are no
    // transform: the picture is painted where the box stands. (`inherit` is
    // not in the list: the engine keeps the keyword and does not take the
    // host's transform, for a generated box as for an element.)
    for (const std::string value : {"none", "initial", "unset", "revert", "revert-layer", "translate(0px,0px)",
                                    "scale(1)"}) {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri +
                   ");transform:" + value + "}",
            "<div class=h></div>");
        assert(tiled(bmp, 0, 0, 20, 10, 0, 0));
    }

    // A host's transform is not the box's own: the box stands inside it. With
    // a transform of its own the box has both, one after the other.
    {
        const BitmapRenderer bmp = render(
            host + ".h{transform:translate(5px,5px)}"
                   ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri + ")}",
            "<div class=h></div>");
        assert(tiled(bmp, 5, 5, 20, 10, 5, 5));
        assert(bmp.get_pixel(0, 0) == page);
    }
    {
        const BitmapRenderer bmp = render(
            host + ".h{transform:translate(5px,5px)}"
                   ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri +
                   ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 15, 13, 20, 10, 15, 13));
        // Where the box would stand with the host's transform alone, the part the moved box
        // does not cover.
        assert(all_equal(bmp, 5, 5, 10, 10, page));
        assert(all_equal(bmp, 5, 5, 20, 8, page));
    }

    // An `::after` is the same box at the end of its host.
    {
        const BitmapRenderer bmp = render(
            host + ".h::after{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri +
                   ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 10, 8, 20, 10, 10, 8));
        assert(all_equal(bmp, 0, 0, 10, 10, page));
        assert(all_equal(bmp, 0, 0, 20, 8, page));
    }

    // An atomic inline: a tile at the box's centre, moved with the box.
    {
        const BitmapRenderer bmp = render(
            host + inline_text +
                ".h::before{content:\"x\";display:inline-block;width:30px;height:20px;"
                "background:url(" + uri + ") no-repeat 50% 50%;transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 24, 17, 2, 2, 24, 17));
        assert(bmp.get_pixel(14, 9) == page);
        assert(bmp.get_pixel(23, 17) == page);
        assert(bmp.get_pixel(26, 17) == page);
    }

    // A flex item: the generated box is blockified into an item of its own,
    // which is painted where the transform puts it.
    {
        const BitmapRenderer bmp = render(
            host + inline_text + ".h{display:flex}"
                   ".h::before{content:\"x\";background:url(" + uri + ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        const int w = static_cast<int>(std::lround(
            FontRenderer::instance().measure_text("x", 16.0f, 400, "monospace", false, true)));
        assert(tiled(bmp, 10, 8, w, 2, 10, 8));
        assert(bmp.get_pixel(w + 10, 8) == page);
        assert(bmp.get_pixel(0, 0) == page);
    }

    // A float, and an absolutely positioned box: laid out where it is, painted
    // where the transform puts it.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;float:left;width:20px;height:10px;"
                   "background:url(" + uri + ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 10, 8, 20, 10, 10, 8));
        assert(all_equal(bmp, 0, 0, 10, 10, page));
        assert(all_equal(bmp, 0, 0, 20, 8, page));
    }
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";position:absolute;left:4px;top:2px;width:20px;height:10px;"
                   "background:url(" + uri + ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 14, 10, 20, 10, 14, 10));
        assert(all_equal(bmp, 4, 2, 10, 10, page));
        assert(all_equal(bmp, 4, 2, 20, 8, page));
    }

    // The host's `overflow: hidden` clips the box where the transform puts it:
    // the 20x10 box at (10, 14) shows the part of it inside the 20x20 host.
    {
        const BitmapRenderer bmp = render(
            ".h{background:rgb(1,2,3);width:20px;height:20px;margin:0;color:transparent;overflow:hidden}"
            ".h::before{content:\"x\";display:block;width:20px;height:10px;background:url(" + uri +
            ");transform:translate(10px,14px)}",
            "<div class=h></div>");
        assert(tiled(bmp, 10, 14, 10, 6, 10, 14));
        assert(bmp.get_pixel(20, 14) == page);
        assert(bmp.get_pixel(10, 20) == page);
        assert(bmp.get_pixel(0, 0) == page);
    }

    // A transform makes a stacking context of the box, which is painted above
    // a later in-flow block: the red box at (10, 8)-(29, 17) covers the blue
    // block that follows it in flow at (0, 10)-(19, 29), where an
    // untransformed `::before` is painted before it.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"x\";display:block;width:20px;height:10px;background:rgb(255,0,0);"
                   "transform:translate(10px,8px)}"
                   ".s{width:20px;height:20px;background:rgb(0,0,255)}",
            "<div class=h><div class=s></div></div>");
        assert(bmp.get_pixel(12, 12) == red);
        assert(bmp.get_pixel(5, 12) == blue);
        assert(bmp.get_pixel(12, 20) == blue);
    }

    // An inline generated box is a run of text in its host's line, and a box
    // that is not atomic inline-level is not transformable (CSS Transforms 1
    // section 3): the transform moves nothing, the run's picture is painted
    // over its content area where the run stands, and nothing is painted where
    // the transform would put a box of its own.
    {
        const BitmapRenderer bmp = render(
            host + inline_text +
                ".h::before{content:\"ab\";display:inline;background:url(" + uri +
                ");transform:translate(10px,8px)}",
            "<div class=h></div>");
        FontRenderer& fonts = FontRenderer::instance();
        const auto [ascent, descent] = fonts.em_ascent_descent(16.0f, 400, "monospace", false, 5);
        const int content = static_cast<int>(std::lround(ascent)) + static_cast<int>(std::lround(descent));
        const int word = static_cast<int>(std::lround(fonts.measure_text("ab", 16.0f, 400, "monospace", false, true)));
        const int top = static_cast<int>(std::floor((20 - content) / 2.0f));
        assert(tiled(bmp, 0, top, word, content, 0, top));
        assert(bmp.get_pixel(word, top) == page);
        assert(bmp.get_pixel(0, top + content) == page);
        assert(all_equal(bmp, word + 1, top + 8, 40, content, page));
    }
}
