// Phase 798: a conic-gradient background paints its sweep. The longhand
// accepted `conic-gradient(` as a background-image, cleared the paint, and
// the box silently kept its background colour — the branch finding 787
// named, and the last of the three gradient forms in it. The parse covers
// `from <angle>`, `at <position>`, and stops positioned in deg, grad, turn,
// rad or percentages; the sweep sampler takes atan2 about the centre from 12
// o'clock clockwise, and the stops share the linear parser's fixup and
// tiling helpers verbatim, with stops outside the turn clamped to its ends.
//
// The expected values are the pixel centres' answers — the angle of the
// centre's offset from 12 o'clock, normalized over the turn, then the stop
// list's blend — cross-checked against an independent walk of the same
// arithmetic. No pixel centre sits exactly on a sweep axis (each is half a
// pixel off), so the honest answers are near the axis colours, not them.
TEST(a_conic_gradient_background_paints_its_sweep) {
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

    const litebird::Color kBlue{0, 0, 255, 255};

    // The (r, b) pair the red/blue ramp answers at a pixel.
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
    // 1. `red 0deg, blue 90deg` about the centre: the sweep runs clockwise
    //    from 12 o'clock, so the north pixel (half a pixel east of the
    //    axis) reads (249, 6), the 45-degree diagonal (118, 137), and
    //    everything from 90 degrees on is blue — the ramp is a quarter
    //    turn long.
    // ----------------------------------------------------------------
    auto sweep = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:conic-gradient(#ff0000 0deg,#0000ff 90deg)"
        "}</style><div id=t></div>", 40, 40);
    const std::pair<int, int> north{249, 6};
    const std::pair<int, int> diag{118, 137};
    const bool n_ok = rb_is(sweep.get_pixel(20, 5), north);
    if (!n_ok) std::cerr << "north: " << rb(sweep.get_pixel(20, 5)).first << "," << rb(sweep.get_pixel(20, 5)).second << "\n";
    assert(n_ok);
    const bool d_ok = rb_is(sweep.get_pixel(29, 11), diag);
    if (!d_ok) std::cerr << "diag: " << rb(sweep.get_pixel(29, 11)).first << "," << rb(sweep.get_pixel(29, 11)).second << "\n";
    assert(d_ok);
    const bool e_ok = rb_is(sweep.get_pixel(35, 20), kBlueRb);
    assert(e_ok);
    const bool s_ok = rb_is(sweep.get_pixel(20, 35), kBlueRb);
    assert(s_ok);
    const bool w_ok = rb_is(sweep.get_pixel(5, 20), kBlueRb);
    assert(w_ok);

    // ----------------------------------------------------------------
    // 2. `from 90deg` starts the sweep at 3 o'clock: the north pixel wraps
    //    past the ramp's end to blue, the east pixel is at the sweep's
    //    start — (250, 5).
    // ----------------------------------------------------------------
    auto shifted = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:conic-gradient(from 90deg,#ff0000 0deg,#0000ff 90deg)"
        "}</style><div id=t></div>", 40, 40);
    const bool n2_ok = rb_is(shifted.get_pixel(20, 5), kBlueRb);
    assert(n2_ok);
    const bool e2_ok = rb_is(shifted.get_pixel(35, 20), std::pair<int, int>{250, 5});
    if (!e2_ok) std::cerr << "shifted east: " << rb(shifted.get_pixel(35, 20)).first << ","
                          << rb(shifted.get_pixel(35, 20)).second << "\n";
    assert(e2_ok);

    // ----------------------------------------------------------------
    // 3. `at 10px 5px` moves the centre: the pixel above it is half a
    //    pixel off the new axis — (237, 18) — and the box's far side is
    //    blue.
    // ----------------------------------------------------------------
    auto moved = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:conic-gradient(at 10px 5px,#ff0000 0deg,#0000ff 90deg)"
        "}</style><div id=t></div>", 40, 40);
    const bool n3_ok = rb_is(moved.get_pixel(10, 0), std::pair<int, int>{237, 18});
    if (!n3_ok) std::cerr << "moved north: " << rb(moved.get_pixel(10, 0)).first << ","
                          << rb(moved.get_pixel(10, 0)).second << "\n";
    assert(n3_ok);
    const bool e3_ok = rb_is(moved.get_pixel(25, 5), kBlueRb);
    assert(e3_ok);

    // ----------------------------------------------------------------
    // 4. Unpinned stops spread between their pinned neighbours — and with
    //    none pinned, that is red at 0, green at *half* the line and blue
    //    at the end (§3.4.3), not thirds: the pixel a half-pixel north of
    //    the centre is 1.1% into the red-green ramp — (252, 0), green 3 —
    //    and the angle units agree: the same gradient written `from 0turn
    //    ... 0grad, ... 100grad` answers pixel for pixel what the deg
    //    form does.
    // ----------------------------------------------------------------
    auto thirds = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:conic-gradient(#ff0000,#00ff00,#0000ff)"
        "}</style><div id=t></div>", 40, 40);
    const bool t4_ok = rb_is(thirds.get_pixel(20, 5), std::pair<int, int>{252, 0});
    if (!t4_ok) std::cerr << "thirds north: " << rb(thirds.get_pixel(20, 5)).first << ","
                          << rb(thirds.get_pixel(20, 5)).second << "\n";
    assert(t4_ok);
    assert(thirds.get_pixel(20, 5).g == 3);
    auto units = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:conic-gradient(from 0turn at 20px 20px,#ff0000 0grad,#0000ff 100grad)"
        "}</style><div id=t></div>", 40, 40);
    for (const int x : {20, 29, 35}) {
        assert(units.get_pixel(x, 5).r == sweep.get_pixel(x, 5).r &&
               units.get_pixel(x, 5).b == sweep.get_pixel(x, 5).b);
        assert(units.get_pixel(x, 20).r == sweep.get_pixel(x, 20).r &&
               units.get_pixel(x, 20).b == sweep.get_pixel(x, 20).b);
    }

    // ----------------------------------------------------------------
    // 5. `repeating-conic-gradient` rides the tiling Phase 787 built: a
    //    half-turn period makes four sectors — north red (252, 3), east
    //    halfway down the ramp (125, 130), south blue's end (3, 252), west
    //    the other halfway (130, 125).
    // ----------------------------------------------------------------
    auto repeating = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:repeating-conic-gradient(#ff0000 0deg,#0000ff 180deg)"
        "}</style><div id=t></div>", 40, 40);
    const bool r1_ok = rb_is(repeating.get_pixel(20, 5), std::pair<int, int>{252, 3});
    if (!r1_ok) std::cerr << "repeating north: " << rb(repeating.get_pixel(20, 5)).first << ","
                          << rb(repeating.get_pixel(20, 5)).second << "\n";
    assert(r1_ok);
    const bool r2_ok = rb_is(repeating.get_pixel(35, 20), std::pair<int, int>{125, 130});
    if (!r2_ok) std::cerr << "repeating east: " << rb(repeating.get_pixel(35, 20)).first << ","
                          << rb(repeating.get_pixel(35, 20)).second << "\n";
    assert(r2_ok);
    const bool r3_ok = rb_is(repeating.get_pixel(20, 35), std::pair<int, int>{3, 252});
    assert(r3_ok);
    const bool r4_ok = rb_is(repeating.get_pixel(5, 20), std::pair<int, int>{130, 125});
    assert(r4_ok);
    // The rings are visible: north and south differ, where the plain
    // half-turn gradient has long since settled on blue.
    assert(repeating.get_pixel(20, 5).r != repeating.get_pixel(20, 35).r);

    // ----------------------------------------------------------------
    // 6. A degenerate sweep — every stop pinned to the same angle — is the
    //    last stop's colour, solid.
    // ----------------------------------------------------------------
    auto solid = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background-image:conic-gradient(#ff0000 0deg,#0000ff 0deg)"
        "}</style><div id=t></div>", 40, 40);
    assert(solid.get_pixel(20, 5) == kBlue);
    assert(solid.get_pixel(35, 20) == kBlue);
    assert(solid.get_pixel(39, 39) == kBlue);

    // ----------------------------------------------------------------
    // 7. The `background:` shorthand passes the function through to the
    //    longhand, as it does for the other two gradient forms.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:40px;height:40px;"
        "background:conic-gradient(#ff0000 0deg,#0000ff 90deg)"
        "}</style><div id=t></div>", 40, 40);
    for (const int x : {20, 29, 35}) {
        assert(shorthand.get_pixel(x, 5) == sweep.get_pixel(x, 5));
        assert(shorthand.get_pixel(x, 20) == sweep.get_pixel(x, 20));
    }
}
