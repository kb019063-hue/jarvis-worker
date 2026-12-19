// Phase 826: background-position, background-size and background-repeat are
// per layer. The shorthand flattened every layer's position, size and repeat
// into one shared value, and the longhands were single-valued, so a
// multi-layer page could not position its layers differently (the task row's
// "shorthand's position/size pairs" item). Now the three longhands are comma
// lists that repeat across the layer count the way the clip and origin lists
// do, and the shorthand parses each piece's <bg-position> [/ <bg-size>] pair
// and repeat keyword, emitting the full list with the initial value where a
// piece omitted one. `background-attachment` stays open (row 52).
//
// The tiles are solid 2x2 PPM bitmaps in data URIs, so every pin is a solid
// colour; the top layer of each stack is a half-transparent gradient that
// leaves the bottom half to show what the positioned layers did.
TEST(a_background_position_size_and_repeat_are_per_layer) {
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

    // Solid 2x2 P6 bitmaps: `P6\n2 2\n255\n` plus four copies of the pixel.
    const std::string red_uri =
        "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQr/AAD/AAD/AAD/AAA=";
    const std::string green_uri =
        "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQoA/wAA/wAA/wAA/wA=";

    const litebird::Color kRed{255, 0, 0, 255};
    const litebird::Color kGreen{0, 255, 0, 255};
    const litebird::Color kBlue{0, 0, 255, 255};
    const litebird::Color kWhite{255, 255, 255, 255};
    const litebird::Color kDarkBlue{0, 0, 139, 255};

    // ----------------------------------------------------------------
    // 1. Per-layer positions: three layers — the half-blue gradient on
    //    top, then red at 10px 30px and green at 20px 30px, each 2x2 and
    //    not repeated — inside the transparent bottom half, where the
    //    tiles show: red at [10, 12) and green at [20, 22). One shared
    //    position would have put them at the same place.
    // ----------------------------------------------------------------
    auto positions = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:linear-gradient(to top,transparent 50%,#0000ff 50%),"
        "url(" + red_uri + "),url(" + green_uri + ");"
        "background-position:0 0,10px 30px,20px 30px;"
        "background-repeat:no-repeat,no-repeat,no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(positions.get_pixel(20, 6) == kBlue);
    assert(positions.get_pixel(10, 30) == kRed);
    assert(positions.get_pixel(11, 30) == kRed);
    assert(positions.get_pixel(12, 30) == kWhite);
    assert(positions.get_pixel(20, 30) == kGreen);
    assert(positions.get_pixel(21, 30) == kGreen);
    assert(positions.get_pixel(22, 30) == kWhite);

    // ----------------------------------------------------------------
    // 2. Per-layer sizes: the bottom layer's 2x2 red tile scaled to fill
    //    the box (`auto, 40px 40px`) shows red everywhere under the top
    //    half's transparent part.
    // ----------------------------------------------------------------
    auto sizes = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:linear-gradient(to top,transparent 50%,#0000ff 50%),"
        "url(" + red_uri + ");"
        "background-size:auto,40px 40px;"
        "background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(sizes.get_pixel(20, 6) == kBlue);
    assert(sizes.get_pixel(10, 30) == kRed);
    assert(sizes.get_pixel(39, 39) == kRed);

    // ----------------------------------------------------------------
    // 3. A percentage position centers the tile: a 20x20 red tile at
    //    `50% 50%` of a 40px box sits at (10, 10).
    // ----------------------------------------------------------------
    auto centered = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background-image:url(" + red_uri + ");"
        "background-size:20px 20px;background-position:50% 50%;"
        "background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(centered.get_pixel(10, 10) == kRed);
    assert(centered.get_pixel(29, 29) == kRed);
    assert(centered.get_pixel(9, 10) == kWhite);
    assert(centered.get_pixel(30, 30) == kWhite);

    // ----------------------------------------------------------------
    // 4. The shorthand's position/size pair: `url(...) 10px 5px / 20px
    //    20px no-repeat` tiles 20x20 at (10, 5) over the shorthand's
    //    colour; the slash needs no spaces either.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:url(" + red_uri + ") 10px 5px / 20px 20px no-repeat #00008b"
        "}</style><div id=t></div>", 40, 40);
    assert(shorthand.get_pixel(10, 5) == kRed);
    assert(shorthand.get_pixel(29, 24) == kRed);
    assert(shorthand.get_pixel(30, 25) == kDarkBlue);
    assert(shorthand.get_pixel(9, 5) == kDarkBlue);
    auto attached = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:url(" + red_uri + ") 10px 5px/20px 20px no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(attached.get_pixel(10, 5) == kRed);
    assert(attached.get_pixel(29, 24) == kRed);
    assert(attached.get_pixel(30, 25) == kWhite);

    // ----------------------------------------------------------------
    // 5. Two layers through the shorthand, each with its own position:
    //    green at 20px 20px on top, red at 0 0 beneath, neither repeated.
    // ----------------------------------------------------------------
    auto two = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background:url(" + green_uri + ") 20px 20px no-repeat,url(" + red_uri + ") 0 0 no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(two.get_pixel(0, 0) == kRed);
    assert(two.get_pixel(20, 20) == kGreen);
    assert(two.get_pixel(2, 2) == kWhite);
    assert(two.get_pixel(25, 25) == kWhite);

    // ----------------------------------------------------------------
    // 6. Per-axis repeat, per layer: the bottom red tile repeats only
    //    along x (`no-repeat, repeat-x`) at y 30px, so rows 30-31 are red
    //    across the box and the rest of the bottom half stays white.
    // ----------------------------------------------------------------
    auto repeat_x = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:linear-gradient(to top,transparent 50%,#0000ff 50%),"
        "url(" + red_uri + ");"
        "background-repeat:no-repeat,repeat-x;"
        "background-position:0 0,0 30px"
        "}</style><div id=t></div>", 40, 40);
    assert(repeat_x.get_pixel(20, 6) == kBlue);
    assert(repeat_x.get_pixel(5, 30) == kRed);
    assert(repeat_x.get_pixel(35, 31) == kRed);
    assert(repeat_x.get_pixel(5, 32) == kWhite);
    assert(repeat_x.get_pixel(5, 25) == kWhite);

    // ----------------------------------------------------------------
    // 7. The grammar is real where the resolver reads it, and tolerant
    //    where it does not: a bare number drops the longhand's list (the
    //    image keeps the default position), while the shorthand leaves a
    //    length in a unit it does not read out of the pair entirely —
    //    `url(...) 10` paints at 0 0, repeating, as the engine did before
    //    the pair was read. A positioned `repeat` wraps its phase (Phase
    //    1180): the tile the position names stands where the position puts
    //    it and the tiling runs both ways from it, so the band is covered
    //    from the box's own edge — `30px 30` on a 40px box paints (0, 0).
    // ----------------------------------------------------------------
    auto bad_longhand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background-image:url(" + red_uri + ");"
        "background-position:10,0;background-repeat:no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(bad_longhand.get_pixel(0, 0) == kRed);
    assert(bad_longhand.get_pixel(10, 10) == kWhite);
    auto em_shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:url(" + red_uri + ") 1em 2em"
        "}</style><div id=t></div>", 40, 40);
    assert(em_shorthand.get_pixel(0, 0) == kRed);
    assert(em_shorthand.get_pixel(5, 5) == kRed);
    auto four_value = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:url(" + red_uri + ") no-repeat right 3px center"
        "}</style><div id=t></div>", 40, 40);
    assert(four_value.get_pixel(0, 0) == kRed);
    assert(four_value.get_pixel(10, 10) == kWhite);
    auto slash_colour = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:rgb(255 0 0 / 1) url(" + green_uri + ") no-repeat"
        "}</style><div id=t></div>", 40, 40);
    assert(slash_colour.get_pixel(0, 0) == kGreen);
    assert(slash_colour.get_pixel(5, 5) == kRed);
    auto px_bare_mix = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:url(" + red_uri + ") 30px 30"
        "}</style><div id=t></div>", 40, 40);
    assert(px_bare_mix.get_pixel(0, 0) == kRed);

    // The single-layer defaults are unchanged: no position, no size, no
    // repeat, and the tiles land where Phase 662 pinned them.
    auto plain = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:4px;height:4px;background-image:url(" + green_uri + ")"
        "}</style><div id=t></div>", 40, 40);
    assert(plain.get_pixel(0, 0) == kGreen);
    assert(plain.get_pixel(2, 0) == kGreen);
    assert(plain.get_pixel(10, 10) == kWhite);
}
