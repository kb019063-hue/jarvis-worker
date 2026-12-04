// Phase 787: a repeating-linear-gradient background repeats its stops. The
// longhand recognised `repeating-linear-gradient(` and accepted it as a
// background-image, then dropped it and painted nothing. The repeating form's
// argument grammar is the plain form's whole (CSS Images 3 §3.4.4), so the
// parser takes both prefixes and bakes the repetition into the stop list at
// resolve time: the §3.4.3 fixup runs first, then the stops tile at the
// period last-minus-first — a zero period is the last stop's colour, solid —
// and the painter is handed an ordinary gradient that already repeats.
//
// The interpolation runs over the pixel centres (t = (x + 0.5) / width), so
// the expected values below are the centres' blends, cross-checked against an
// independent walk of the same arithmetic.
TEST(a_repeating_linear_gradient_background_repeats_its_stops) {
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

    const litebird::Color kWhite{255, 255, 255, 255};

    // ----------------------------------------------------------------
    // 1. Red 0% to blue 25% at 90deg on a 40-pixel box: the period is ten
    //    pixels, and the row reads (red channel, blue channel) = (242, 13),
    //    (217, 38), ..., (13, 242) and then starts over — pixel x answers
    //    what pixel x + 10 answers, for x = 0..29. The plain gradient with
    //    the same stops agrees on the first period and clamps to blue after
    //    it: that clamp is the difference the repetition makes.
    // ----------------------------------------------------------------
    auto repeating = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:10px;"
        "background-image:repeating-linear-gradient(90deg,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int x = 0; x < 40; ++x) {
        const litebird::Color c = repeating.get_pixel(x, 0);
        // The centre's fraction through its ten-pixel period: the blend from
        // red to blue, the red channel 255 minus it and the blue it.
        const float frac = (x + 0.5f) / 10.0f - std::floor((x + 0.5f) / 10.0f);
        const int f = static_cast<int>(std::lround(255.0f * frac));
        const litebird::Color want{static_cast<unsigned char>(255 - f), 0,
                                   static_cast<unsigned char>(f), 255};
        if (c != want) std::cerr << "repeating (" << x << ",0): " << static_cast<int>(c.r)
                                 << "," << static_cast<int>(c.b) << ", want " << static_cast<int>(want.r)
                                 << "," << static_cast<int>(want.b) << "\n";
        assert(c == want);
    }
    for (int x = 0; x < 30; ++x) {
        assert(repeating.get_pixel(x, 0) == repeating.get_pixel(x + 10, 0));
    }
    // Below the box the page is untouched.
    assert(repeating.get_pixel(0, 10) == kWhite);

    auto plain = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:10px;"
        "background-image:linear-gradient(90deg,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int x = 0; x < 10; ++x) {
        assert(plain.get_pixel(x, 0) == repeating.get_pixel(x, 0));
    }
    const litebird::Color kBlue{0, 0, 255, 255};
    for (int x = 10; x < 40; ++x) {
        if (plain.get_pixel(x, 0) != kBlue) {
            std::cerr << "plain (" << x << ",0): " << static_cast<int>(plain.get_pixel(x, 0).r)
                      << "," << static_cast<int>(plain.get_pixel(x, 0).b) << "\n";
        }
        assert(plain.get_pixel(x, 0) == kBlue);
    }

    // ----------------------------------------------------------------
    // 2. Every stop pinned to one position: the period is zero and the
    //    paint is the last stop's colour, solid, per §3.4.4.
    // ----------------------------------------------------------------
    auto solid = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:10px;"
        "background-image:repeating-linear-gradient(90deg,#ff0000 25%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int x = 0; x < 40; x += 7) {
        if (solid.get_pixel(x, 0) != kBlue) {
            std::cerr << "solid (" << x << ",0): " << static_cast<int>(solid.get_pixel(x, 0).r)
                      << "," << static_cast<int>(solid.get_pixel(x, 0).b) << "\n";
        }
        assert(solid.get_pixel(x, 0) == kBlue);
    }

    // ----------------------------------------------------------------
    // 3. The default angle (180deg, to bottom) repeats down the box: on a
    //    10-pixel-wide, 40-pixel-tall box the same red/blue pair reads
    //    vertically, pixel y answering what pixel y + 10 does.
    // ----------------------------------------------------------------
    auto vertical = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:10px;height:40px;"
        "background-image:repeating-linear-gradient(#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int y = 0; y < 30; ++y) {
        assert(vertical.get_pixel(0, y) == vertical.get_pixel(0, y + 10));
    }
    assert(vertical.get_pixel(0, 0).r == repeating.get_pixel(0, 0).r);
    assert(vertical.get_pixel(0, 9).r == repeating.get_pixel(9, 0).r);

    // ----------------------------------------------------------------
    // 4. Uneven stops repeat as a whole: red 0%, green 10%, blue 25% tiles
    //    the three-stop run every ten pixels — x answers x + 10, and the
    //    two-segment row reads (223, 32) red-green at x = 0 and (0, 191, 64)
    //    green-blue at x = 5, cross-checked against the same walk.
    // ----------------------------------------------------------------
    auto uneven = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:10px;"
        "background-image:repeating-linear-gradient(90deg,#ff0000 0%,#00ff00 10%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int x = 0; x < 30; ++x) {
        assert(uneven.get_pixel(x, 0) == uneven.get_pixel(x + 10, 0));
    }
    const litebird::Color red_green{223, 32, 0, 255};
    const litebird::Color green_blue{0, 191, 64, 255};
    assert(uneven.get_pixel(0, 0) == red_green);
    assert(uneven.get_pixel(5, 0) == green_blue);

    // ----------------------------------------------------------------
    // 5. The shorthand passes the function through to the longhand (its
    //    expander keeps a `repeating-linear-gradient(` token as the
    //    background-image), so `background:` paints the same fill.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:10px;"
        "background:repeating-linear-gradient(90deg,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int x = 0; x < 30; ++x) {
        assert(shorthand.get_pixel(x, 0) == repeating.get_pixel(x, 0));
    }
}
