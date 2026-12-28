// Phase 832: background-attachment positions its layers. The longhand was
// accepted, carried, and ignored — every layer painted as `scroll`. Now the
// attachment is a per-layer list like the other per-layer fields, the
// shorthand reads the keyword per piece, and a `fixed` layer positions and
// sizes its tiles against the viewport (the display list's viewport rect,
// the root box's border box) while its painting area stays the box's own
// clip. `local` renders as `scroll`: the engine scrolls only the document,
// and only at shell level, so no content box has a scroll offset to attach
// to — at zero scroll that rendering is the correct one, and the suite pins
// the two as identical.
//
// The tiles are solid 2x2 PPM bitmaps, so every pin is a solid colour.
TEST(a_background_attachment_positions_its_layers) {
    using namespace litebird;

    auto render_html = [](const std::string& html, int w, int h) {
        auto doc = litebird::HtmlParser::parse(html);
        litebird::StyleResolver resolver = litebird::DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(w), static_cast<float>(h));
        auto root = litebird::LayoutTree::build(doc, resolver, static_cast<float>(w),
                                                static_cast<float>(h));
        assert(root);
        const litebird::DisplayList list = litebird::DisplayList::build(root);
        litebird::BitmapRenderer bmp(w, h);
        bmp.clear(litebird::Color::white());
        bmp.render(list);
        return bmp;
    };

    const std::string red_uri =
        "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQr/AAD/AAD/AAD/AAA=";
    const std::string green_uri =
        "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQoA/wAA/wAA/wAA/wA=";

    const litebird::Color kRed{255, 0, 0, 255};
    const litebird::Color kGreen{0, 255, 0, 255};
    const litebird::Color kWhite{255, 255, 255, 255};

    // ----------------------------------------------------------------
    // 1. `fixed` positions against the viewport, `scroll` against the box.
    //    A 20px box at (10,10) in a 40px page: the scroll layer's tile sits
    //    at the box's corner (10,10); the fixed layer's tile sits at the
    //    viewport's corner (0,0), which does not intersect the box's clip —
    //    nothing paints.
    // ----------------------------------------------------------------
    auto scrolled = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:scroll;background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(scrolled.get_pixel(10, 10) == kRed);
    assert(scrolled.get_pixel(11, 11) == kRed);
    assert(scrolled.get_pixel(12, 12) == kWhite);
    auto fixed_layer = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:fixed;background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(fixed_layer.get_pixel(10, 10) == kWhite);
    assert(fixed_layer.get_pixel(20, 20) == kWhite);
    // The same box at the viewport's corner: the fixed tile now intersects
    // the clip, and it paints where the scroll tile painted.
    auto fixed_at_corner = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:0;top:0;width:10px;height:10px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:fixed;background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(fixed_at_corner.get_pixel(0, 0) == kRed);
    assert(fixed_at_corner.get_pixel(1, 1) == kRed);
    assert(fixed_at_corner.get_pixel(2, 2) == kWhite);

    // ----------------------------------------------------------------
    // 2. A fixed layer's percentage position is a share of the viewport's
    //    free space: `50% 50%` centers the 2px tile in the 40px viewport at
    //    (19,19), which the box at (10,10) covers; the box's own corner
    //    stays white.
    // ----------------------------------------------------------------
    auto fixed_centered = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:fixed;background-position:50% 50%;"
        "background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(fixed_centered.get_pixel(19, 19) == kRed);
    assert(fixed_centered.get_pixel(20, 20) == kRed);
    assert(fixed_centered.get_pixel(10, 10) == kWhite);
    assert(fixed_centered.get_pixel(21, 21) == kWhite);

    // ----------------------------------------------------------------
    // 3. Per layer: a fixed red layer at the viewport corner is invisible
    //    from the box at (10,10) while the scroll green layer beside it
    //    paints at the box's corner.
    // ----------------------------------------------------------------
    auto per_layer = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + "),url(" + green_uri + ");"
        "background-attachment:fixed,scroll;"
        "background-repeat:no-repeat,no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(per_layer.get_pixel(10, 10) == kGreen);
    assert(per_layer.get_pixel(11, 11) == kGreen);
    assert(per_layer.get_pixel(12, 12) == kWhite);

    // ----------------------------------------------------------------
    // 4. `cover` sizes against the positioning area: a fixed cover layer
    //    scales the 2px tile to the 40px viewport and fills the box's clip
    //    with red (the tile is solid, so the scaling's blends stay red).
    // ----------------------------------------------------------------
    auto fixed_cover = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:fixed;background-size:cover"
        "}</style><div id=t></div>", 40, 40);
    assert(fixed_cover.get_pixel(10, 10) == kRed);
    assert(fixed_cover.get_pixel(29, 29) == kRed);
    assert(fixed_cover.get_pixel(5, 5) == kWhite);

    // ----------------------------------------------------------------
    // 5. The shorthand reads the keyword per piece, with the initial value
    //    where a piece omits one: the emitted list is fixed,scroll.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background:url(" + red_uri + ") fixed no-repeat,url(" + green_uri + ") no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(shorthand.get_pixel(10, 10) == kGreen);
    assert(shorthand.get_pixel(11, 11) == kGreen);
    assert(shorthand.get_pixel(12, 12) == kWhite);
    auto shorthand_fixed_only = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:0;top:0;width:10px;height:10px;"
        "background:url(" + red_uri + ") fixed 0 0 no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(shorthand_fixed_only.get_pixel(0, 0) == kRed);
    assert(shorthand_fixed_only.get_pixel(1, 1) == kRed);
    assert(shorthand_fixed_only.get_pixel(2, 2) == kWhite);

    // ----------------------------------------------------------------
    // 6. `local` renders as `scroll` at zero scroll — identical pixels —
    //    and an entry the grammar refuses drops the whole list (the layers
    //    keep the initial scroll, painting at the box's corner).
    // ----------------------------------------------------------------
    auto local_layer = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:local;background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(local_layer.get_pixel(10, 10) == kRed);
    for (int y = 0; y < 40; ++y) {
        for (int x = 0; x < 40; ++x) {
            assert(local_layer.get_pixel(x, y) == scrolled.get_pixel(x, y));
        }
    }
    auto bad_list = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{position:absolute;left:10px;top:10px;width:20px;height:20px;"
        "background-image:url(" + red_uri + ");"
        "background-attachment:fixed,stuck;background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(bad_list.get_pixel(10, 10) == kRed);
    assert(bad_list.get_pixel(0, 0) == kWhite);
}
