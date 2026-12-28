// Phase 736, finding 736: a rectangle is painted from its edges. Each edge of
// the mapped rectangle is rounded to a device pixel on its own, and the painted
// size is the distance between the two rounded edges, so two rectangles that
// share an edge in layout share it on the bitmap and one that spans them
// covers exactly what they cover.
//
// Until this phase a plain rectangle was painted with its `x`, `y`, `width`
// and `height` turned into pixels one by one, each truncated toward zero. A
// table cell at x=60.8 of 52.8 then ended at 112, where the cell that spans
// both columns (x=8 of 105.6) ended at 113: the one-pixel column that kept
// `css-color/hsl-clamp-negative-saturation.html` and its `hsla` twin apart,
// and five more pairs with them. The border box rounded its origin and its
// extent apart, so a border could end a pixel outside the background it
// surrounds, and the gradient of a rectangle used its two edges truncated
// while the solid colour under it used the same truncation a different way.

namespace {

litebird::BitmapRenderer render_html(const std::string& html, int w, int h) {
    auto doc = litebird::HtmlParser::parse(html);
    litebird::StyleResolver resolver = litebird::DocumentStyles::build_resolver(
        *doc, nullptr, static_cast<float>(w), static_cast<float>(h));
    auto root = litebird::LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
    assert(root);
    const litebird::DisplayList list = litebird::DisplayList::build(root);
    litebird::BitmapRenderer bmp(w, h);
    bmp.clear(litebird::Color::white());
    bmp.render(list);
    return bmp;
}

// The columns of row `y` that are not the white page, as [first, last].
std::pair<int, int> painted_span(const litebird::BitmapRenderer& bmp, int y, int width) {
    int first = -1, last = -1;
    for (int x = 0; x < width; ++x) {
        if (bmp.get_pixel(x, y) == litebird::Color::white()) continue;
        if (first < 0) first = x;
        last = x;
    }
    return {first, last};
}

} // namespace

TEST(a_rectangle_is_painted_from_its_edges) {
    using namespace litebird;
    const Color red(255, 0, 0, 255), blue(0, 0, 255, 255), white = Color::white();

    // The geometry of the two reftest pages: a table 105.6 wide whose two
    // cells sit at x=8 and x=60.8, 52.8 each, and the reference's one cell at
    // x=8 of 105.6. The cells and the cell that spans them paint the same
    // columns, [8, 113]: the old painter ended the second cell at 112.
    {
        const auto two = render_html(
            "<!doctype html><style>body{margin:0}"
            "#a{position:absolute;left:8px;top:8px;width:52.8px;height:10px;background:#f00}"
            "#b{position:absolute;left:60.8px;top:8px;width:52.8px;height:10px;background:#f00}</style>"
            "<div id=a></div><div id=b></div>", 200, 40);
        const auto one = render_html(
            "<!doctype html><style>body{margin:0}"
            "#c{position:absolute;left:8px;top:8px;width:105.6px;height:10px;background:#f00}</style>"
            "<div id=c></div>", 200, 40);
        assert(painted_span(two, 12, 200) == std::make_pair(8, 113));
        assert(painted_span(one, 12, 200) == std::make_pair(8, 113));
        for (int x = 0; x < 200; ++x) assert(two.get_pixel(x, 12) == one.get_pixel(x, 12));
    }

    // Both axes, and the fractions that add up: a box at 8.6 of 52.6 is
    // [9, 61) — 8.6 rounds to 9 and 61.2 to 61 — where the old painter's
    // truncated origin and extent made it [8, 60). A box at 8.5 of 10.4 is
    // [9, 19) in the rows.
    {
        const auto bmp = render_html(
            "<!doctype html><style>body{margin:0}"
            "#a{position:absolute;left:8.6px;top:8.5px;width:52.6px;height:10.4px;background:#f00}</style>"
            "<div id=a></div>", 200, 40);
        assert(painted_span(bmp, 12, 200) == std::make_pair(9, 60));
        assert(bmp.get_pixel(8, 12) == white);
        assert(bmp.get_pixel(9, 12) == red);
        assert(bmp.get_pixel(60, 12) == red);
        assert(bmp.get_pixel(61, 12) == white);
        for (int y = 0; y < 40; ++y) {
            const bool inside = bmp.get_pixel(30, y) == red;
            assert(inside == (y >= 9 && y <= 18));
        }
    }

    // The solid colour and the gradient of one rectangle cover the same
    // pixels: the gradient used to run from the truncated origin to the
    // truncated far edge, one pixel further than the colour under it.
    {
        const auto bmp = render_html(
            "<!doctype html><style>body{margin:0}"
            "#a{position:absolute;left:8.6px;top:8px;width:52.6px;height:10px;"
            "background-color:#f00;background-image:linear-gradient(#f00,#f00)}</style>"
            "<div id=a></div>", 200, 40);
        assert(painted_span(bmp, 12, 200) == std::make_pair(9, 60));
        assert(bmp.get_pixel(8, 12) == white);
        assert(bmp.get_pixel(60, 12) == red);
        assert(bmp.get_pixel(61, 12) == white);
    }

    // A border is the border box of the same rectangle: its outer edges are
    // the background's. With the origin and the extent rounded apart, the
    // right band of this box was painted at x=61, outside the background.
    {
        const auto bmp = render_html(
            "<!doctype html><style>body{margin:0}"
            "#a{position:absolute;left:8.6px;top:8px;width:52.6px;height:10px;box-sizing:border-box;"
            "border:2px solid #00f;background:#f00}</style>"
            "<div id=a></div>", 200, 40);
        assert(painted_span(bmp, 12, 200) == std::make_pair(9, 60));
        assert(bmp.get_pixel(8, 12) == white);
        assert(bmp.get_pixel(9, 12) == blue);
        assert(bmp.get_pixel(11, 12) == red);
        assert(bmp.get_pixel(58, 12) == red);
        assert(bmp.get_pixel(59, 12) == blue);
        assert(bmp.get_pixel(60, 12) == blue);
        assert(bmp.get_pixel(61, 12) == white);
    }

    // What an integer box paints is unchanged: a 50x50 block at 8,8 is still
    // the pixels 8..57 in both directions.
    {
        const auto bmp = render_html(
            "<!doctype html><style>body{margin:0}"
            "#a{position:absolute;left:8px;top:8px;width:50px;height:50px;background:#f00}</style>"
            "<div id=a></div>", 100, 100);
        assert(painted_span(bmp, 30, 100) == std::make_pair(8, 57));
        assert(bmp.get_pixel(7, 30) == white && bmp.get_pixel(58, 30) == white);
        assert(bmp.get_pixel(30, 7) == white && bmp.get_pixel(30, 58) == white);
    }
}
