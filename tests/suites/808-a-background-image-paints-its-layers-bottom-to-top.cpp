// Phase 808: background-image paints its layers bottom to top. The longhand
// stored one image beside a layer count the clip and origin lists repeated
// against; only that image painted. Now the style carries the whole stack
// (CSS Backgrounds 3 §3.3, first entry topmost), the loader resolves every
// url() layer into the element's Rare slot one per layer, and the emission
// paints bottom to top through the painter's source-over blend, each layer
// clipped to its own background-clip entry and positioned in its own
// background-origin entry. The canvas takes the whole propagating stack too
// (§2.14.2) — before this phase a body radial-gradient was marked propagated
// and painted nowhere, because the canvas only carried a linear gradient.
//
// Every pin below is a solid colour: the assertions sit well clear of the
// stops' blend zones, so no alpha arithmetic is in play.
TEST(a_background_image_paints_its_layers_bottom_to_top) {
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

    // The 2x2 quadrant tile (Phase 662's fixture): red green / blue white.
    const char* const kQuadrantsPpmB64 =
        "UDYKMiAyCjI1NQr/AAAA/wAAAP////8=";
    const std::string uri =
        std::string("data:image/x-portable-pixmap;base64,") + kQuadrantsPpmB64;
    const std::string bogus =
        "data:image/x-portable-pixmap;base64,bm90LWEtcHBt";

    const litebird::Color kRed{255, 0, 0, 255};
    const litebird::Color kGreen{0, 128, 0, 255};
    const litebird::Color kBlue{0, 0, 255, 255};
    const litebird::Color kWhite{255, 255, 255, 255};
    const litebird::Color kDarkBlue{0, 0, 139, 255};

    // ----------------------------------------------------------------
    // 1. Order: the first layer paints last. A top layer that is blue on
    //    the left half and transparent on the right, over a solid red disc:
    //    the left pixel is blue (the top layer wins) and the right one is
    //    red (the bottom layer's disc, bounded by its transparent final
    //    stop, shows through). With the order reversed the left pixel would
    //    be the disc's red.
    // ----------------------------------------------------------------
    auto ordered = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:linear-gradient(to right,#0000ff 50%,transparent 50%),"
        "radial-gradient(circle closest-side,#ff0000 90%,transparent 100%)}"
        "}</style><div id=t></div>", 40, 40);
    assert(ordered.get_pixel(2, 20) == kBlue);
    assert(ordered.get_pixel(35, 20) == kRed);

    // ----------------------------------------------------------------
    // 2. A url() layer under a gradient one: the top half is the gradient's
    //    blue, the bottom half shows the 2x2 tile's quadrants — red at an
    //    even/even pixel, white at odd/odd. Nothing paints where no layer
    //    does, so the tile's pixels are its own.
    // ----------------------------------------------------------------
    auto tiled = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:linear-gradient(to top,transparent 50%,#0000ff 50%),"
        "url(" + uri + ")}"
        "}</style><div id=t></div>", 40, 40);
    assert(tiled.get_pixel(2, 22) == kRed);
    assert(tiled.get_pixel(3, 23) == kWhite);
    assert(tiled.get_pixel(2, 6) == kBlue);

    // ----------------------------------------------------------------
    // 3. `none` is an empty layer that paints nothing and still counts:
    //    both `none, url(...)` and `url(...), none` show the tile alone.
    // ----------------------------------------------------------------
    auto none_first = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background-image:none,url(" + uri + ")}"
        "}</style><div id=t></div>", 40, 40);
    assert(none_first.get_pixel(2, 22) == kRed);
    assert(none_first.get_pixel(2, 6) == kRed);
    auto none_last = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background-image:url(" + uri + "),none}"
        "}</style><div id=t></div>", 40, 40);
    assert(none_last.get_pixel(2, 22) == kRed);

    // ----------------------------------------------------------------
    // 4. The clip list is per layer: the top blue layer clips to the
    //    content box, the bottom red layer to the border box, so the
    //    padding ring shows the bottom layer's red between the green
    //    border band and the blue content. One shared clip would paint the
    //    ring blue.
    // ----------------------------------------------------------------
    auto clipped = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;border:8px solid #008000;padding:6px;"
        "background-image:linear-gradient(#0000ff,#0000ff),"
        "linear-gradient(#ff0000,#ff0000);"
        "background-clip:content-box,border-box}"
        "}</style><div id=t></div>", 80, 80);
    assert(clipped.get_pixel(10, 30) == kRed);
    assert(clipped.get_pixel(30, 30) == kBlue);
    assert(clipped.get_pixel(4, 30) == kGreen);

    // ----------------------------------------------------------------
    // 5. The shorthand takes a layer list; the colour is allowed only in
    //    the final layer. Two layers: the opaque blue top hides the red
    //    beneath. An image plus a colour: the undecodable image paints
    //    nothing and the colour shows. A colour in a non-final layer makes
    //    the whole declaration invalid — the box keeps nothing.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background:linear-gradient(#0000ff,#0000ff),linear-gradient(#ff0000,#ff0000)}"
        "}</style><div id=t></div>", 40, 40);
    assert(shorthand.get_pixel(2, 2) == kBlue);
    auto shorthand_color = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:url(" + bogus + ") #008000}"
        "}</style><div id=t></div>", 40, 40);
    assert(shorthand_color.get_pixel(2, 2) == kGreen);
    auto shorthand_bad = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;background:#008000,linear-gradient(#ff0000,#ff0000)}"
        "}</style><div id=t></div>", 40, 40);
    assert(shorthand_bad.get_pixel(2, 2) == kWhite);

    // ----------------------------------------------------------------
    // 6. The canvas takes the whole propagating stack (§2.14.2). A body
    //    radial gradient with a margin: the disc is computed against the
    //    canvas, so the margin — where the body box paints nothing — is
    //    red at the sides and white at the disc's corners. Before this
    //    phase the box was marked propagated and the image painted
    //    nowhere, leaving the margin white.
    // ----------------------------------------------------------------
    auto canvas_radial = render_html(
        "<!doctype html><style>body{margin:8px;"
        "background-image:radial-gradient(circle closest-side,#ff0000 90%,transparent 100%)}"
        "}</style><p>x</p>", 40, 40);
    assert(canvas_radial.get_pixel(2, 20) == kRed);
    assert(canvas_radial.get_pixel(20, 20) == kRed);
    assert(canvas_radial.get_pixel(2, 2) == kWhite);
    auto canvas_linear = render_html(
        "<!doctype html><style>html{background-image:linear-gradient(#0000ff,#0000ff)}"
        "body{margin:0}</style><p>x</p>", 40, 40);
    assert(canvas_linear.get_pixel(2, 2) == kBlue);
    assert(canvas_linear.get_pixel(38, 38) == kBlue);

    // The single-layer values the earlier phases pinned are unchanged:
    // a dark-blue solid gradient in one layer is exactly what 662's suite
    // holds, and the canvas's own linear path still answers pixel for pixel.
    auto single = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:4px;height:4px;background-image:linear-gradient(#00008b,#00008b)}"
        "}</style><div id=t></div>", 40, 40);
    assert(single.get_pixel(1, 1) == kDarkBlue);
    assert(single.get_pixel(10, 10) == kWhite);
}
