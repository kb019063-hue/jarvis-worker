// Phase 797: a radial-gradient background paints its ending shape. The
// longhand accepted `radial-gradient(` as a background-image, cleared the
// paint, and the box silently kept its background colour — the shape finding
// 787 named for the repeating linear form, one branch over. The parse covers
// circle/ellipse, the four size keywords and explicit radii, and `at`
// positions; the sampler normalizes the point onto the ending shape and
// computes concrete radii from the painting bounds per the size keywords,
// returning the last stop's colour for a degenerate zero radius.
//
// The expected values are the pixel centres' answers — distance from the
// centre normalized onto the ending shape, then the stop list's blend —
// cross-checked against an independent walk of the same arithmetic.
TEST(a_radial_gradient_background_paints_its_ending_shape) {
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
    const litebird::Color kBlue{0, 0, 255, 255};

    // An (r, b) pair the red/blue ramp answers; the ramp is red at 0 and
    // blue at a quarter of the ending shape, so the pair pins both channels.
    auto rb = [](const litebird::Color& c) {
        return std::pair<int, int>{c.r, c.b};
    };
    // The pair is built outside every assert: `assert` is a macro, and a
    // brace-init or template argument list inside it splits on its commas.
    auto rb_is = [](const litebird::Color& c, const std::pair<int, int>& want) {
        return c.r == want.first && c.b == want.second;
    };
    const std::pair<int, int> kBlueRb{0, 255};

    // ----------------------------------------------------------------
    // 1. `circle 10px at 20px 20px`: the radius is ten pixels about the
    //    box's centre, red to blue across the first quarter — two and a
    //    half pixels — so the row through the centre reads blue, (94, 161),
    //    (183, 72), (183, 72), (94, 161), blue, and the column the same.
    // ----------------------------------------------------------------
    auto circle = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:radial-gradient(circle 10px at 20px 20px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> row[9] = {{0, 255}, {0, 255}, {94, 161}, {183, 72}, {183, 72},
                                        {94, 161}, {0, 255}, {0, 255}, {0, 255}};
    for (int i = 0; i < 9; ++i) {
        const auto got = rb(circle.get_pixel(16 + i, 20));
        if (got != row[i]) std::cerr << "circle row (" << 16 + i << ",20): " << got.first << ","
                                     << got.second << ", want " << row[i].first << "," << row[i].second << "\n";
        assert(got == row[i]);
    }
    for (const int y : {0, 10, 15, 25, 30, 39}) {
        const std::pair<int, int> want_1{0, 255};
    const bool ok_1 = rb_is(circle.get_pixel(20, y), want_1);
    if (!ok_1) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_1);
    }
    const std::pair<int, int> want_2{183, 72};
    const bool ok_2 = rb_is(circle.get_pixel(20, 20), want_2);
    if (!ok_2) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_2);
    // The whole box is painted — a radial gradient has no edges to stop at.
    assert(circle.get_pixel(0, 0) != kWhite);

    // ----------------------------------------------------------------
    // 2. The default size is farthest-corner: with no size word the circle
    //    reaches the box's farthest corner, 28.28 pixels from the centre,
    //    so the centre pixel sits at a tenth of the ramp — (230, 26) — and
    //    everything past the first quarter is blue.
    // ----------------------------------------------------------------
    auto corner = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:radial-gradient(circle at 20px 20px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> want_3{230, 26};
    const bool ok_3 = rb_is(corner.get_pixel(20, 20), want_3);
    if (!ok_3) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_3);
    const std::pair<int, int> want_4{0, 255};
    const bool ok_4 = rb_is(corner.get_pixel(30, 20), want_4);
    if (!ok_4) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_4);
    const std::pair<int, int> want_5{0, 255};
    const bool ok_5 = rb_is(corner.get_pixel(39, 39), want_5);
    if (!ok_5) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_5);

    // ----------------------------------------------------------------
    // 3. `ellipse 25% 50%`: the radii are percentages of the box — ten by
    //    twenty pixels — and the centre pixel's position on that shape is
    //    a fifth of the way along the ramp: (198, 57). The same pixel sat
    //    at 28% on the circle: the shape, not the point, decides.
    // ----------------------------------------------------------------
    auto ellipse = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:radial-gradient(ellipse 25% 50% at 20px 20px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> want_6{198, 57};
    const bool ok_6 = rb_is(ellipse.get_pixel(20, 20), want_6);
    if (!ok_6) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_6);

    // ----------------------------------------------------------------
    // 4. The size keywords part ways on an off-centre circle at (10, 5),
    //    whose distances are left 10, right 30, top 5, bottom 35:
    //    `closest-side` takes the five-pixel top gap — the centre pixel is
    //    14% along the ramp, (111, 144) — and `farthest-side` the
    //    thirty-five-pixel bottom one — 2% along, (234, 21).
    // ----------------------------------------------------------------
    auto closest = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:radial-gradient(circle closest-side at 10px 5px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> want_7{111, 144};
    const bool ok_7 = rb_is(closest.get_pixel(10, 5), want_7);
    if (!ok_7) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_7);
    const std::pair<int, int> want_8{0, 255};
    const bool ok_8 = rb_is(closest.get_pixel(5, 5), want_8);
    if (!ok_8) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_8);
    auto farthest = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:radial-gradient(circle farthest-side at 10px 5px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> want_9{234, 21};
    const bool ok_9 = rb_is(farthest.get_pixel(10, 5), want_9);
    if (!ok_9) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_9);

    // ----------------------------------------------------------------
    // 5. A degenerate ending shape — a zero radius — is the last stop's
    //    colour, solid, per §3.5.4.
    // ----------------------------------------------------------------
    auto degenerate = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:radial-gradient(circle 0px at 20px 20px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    assert(degenerate.get_pixel(20, 20) == kBlue);
    assert(degenerate.get_pixel(0, 0) == kBlue);
    assert(degenerate.get_pixel(39, 39) == kBlue);

    // ----------------------------------------------------------------
    // 6. `repeating-radial-gradient` rides the tiling Phase 787 built: the
    //    period is a quarter of the shape, so the fill rings — the centre
    //    pixel answers (183, 72) as before, and pixels half a ring out on
    //    either side read the second ring's ramp, (202, 53) and (100, 155).
    // ----------------------------------------------------------------
    auto repeating = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:repeating-radial-gradient(circle 10px at 20px 20px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> want_10{183, 72};
    const bool ok_10 = rb_is(repeating.get_pixel(20, 20), want_10);
    if (!ok_10) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_10);
    const std::pair<int, int> want_11{202, 53};
    const bool ok_11 = rb_is(repeating.get_pixel(14, 20), want_11);
    if (!ok_11) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_11);
    const std::pair<int, int> want_12{100, 155};
    const bool ok_12 = rb_is(repeating.get_pixel(26, 20), want_12);
    if (!ok_12) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_12);
    // The rings are visible: two pixels away from the centre the colour has
    // wrapped back to near-red, where the plain gradient is long since blue.
    assert(repeating.get_pixel(14, 20) != circle.get_pixel(14, 20));

    // ----------------------------------------------------------------
    // 7. The `background:` shorthand passes the function through to the
    //    longhand, as Phase 787's repetition does for the linear form.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background:radial-gradient(circle 10px at 20px 20px,#ff0000 0%,#0000ff 25%)"
        "}</style><div id=t></div>", 40, 40);
    for (int x = 0; x < 40; x += 9) {
        assert(shorthand.get_pixel(x, 20) == circle.get_pixel(x, 20));
    }

    // (`conic-gradient(` sat in the accepted-but-unpainted branch beside
    // this phase's repair; Phase 798 painted it, and its sweep is that
    // suite's to pin.)
    (void)kWhite;

    // ----------------------------------------------------------------
    // 8. Phase 872: a corner-sized *ellipse* passes through its corner
    //    (CSS Images 3 §3.2.1 — the side keyword's aspect ratio, scaled so
    //    the ellipse meets the corner), where this phase's sampler took the
    //    side radii as they are and the default `radial-gradient(red,
    //    blue)` — `ellipse farthest-corner` — ended at the sides, √2 too
    //    small in a box whose centre is the gradient's. The pairs below are
    //    the standard's arithmetic on the pixel centres: in a 200x100 box
    //    the ending shape is 141.42 x 70.71 (not 100 x 50), so (150, 50)
    //    sits 35.7% along the ramp, where the old sampler put 50.5%; and
    //    the last stop is reached only at the corner, (199, 99), not at the
    //    side, (199, 50). `closest-corner at 50px 25px` ends at 70.71 x
    //    35.36 (not 50 x 25) and (75, 37) reads half the ramp. The circles
    //    pinned above needed nothing: a corner-sized circle was already the
    //    corner's distance.
    // ----------------------------------------------------------------
    auto default_ellipse = render_html(
        "<!doctype html><body style=\"margin:0\">"
        "<div style=\"width:200px;height:100px;"
        "background-image:radial-gradient(rgb(255,0,0), rgb(0,0,255))\"></div>", 200, 100);
    const std::pair<int, int> want_13{164, 91};
    const bool ok_13 = rb_is(default_ellipse.get_pixel(150, 50), want_13);
    if (!ok_13) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_13);
    const std::pair<int, int> want_14{76, 179};
    const bool ok_14 = rb_is(default_ellipse.get_pixel(199, 50), want_14);
    if (!ok_14) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_14);
    const std::pair<int, int> want_15{2, 253};
    const bool ok_15 = rb_is(default_ellipse.get_pixel(199, 99), want_15);
    if (!ok_15) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_15);

    auto closest_corner = render_html(
        "<!doctype html><body style=\"margin:0\">"
        "<div style=\"width:200px;height:100px;"
        "background-image:radial-gradient(ellipse closest-corner at 50px 25px,"
        "rgb(255,0,0), rgb(0,0,255))\"></div>", 200, 100);
    const std::pair<int, int> want_16{126, 129};
    const bool ok_16 = rb_is(closest_corner.get_pixel(75, 37), want_16);
    if (!ok_16) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_16);
    const std::pair<int, int> want_17{0, 255};
    const bool ok_17 = rb_is(closest_corner.get_pixel(120, 60), want_17);
    if (!ok_17) std::cerr << "rb mismatch at line " << __LINE__ << "\n";
    assert(ok_17);
}
