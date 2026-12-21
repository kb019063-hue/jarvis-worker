// Phase 1326, finding 1326: where two borders of different colours meet at a
// corner, Chromium 158 divides the corner square along the diagonal from the
// inner corner to the outer corner and anti-aliases each edge's colour along
// it (CSS Backgrounds 3 §5.1), so the square carries both colours with the
// area each one covers. The engine painted the square with one edge's colour
// over the other — the vertical band's, being painted last — and kept the
// diagonal out of it: 126 differing pixels over four corners on the
// four-colour probe (Finding 1262), 72 after Phase 1302 (Finding 1302).
//
// The corner pass now repaints each square from the two edges' tones with
// the diagonal's area coverage per pixel: the side edge's colour with the
// fraction of the pixel on its half of the line over the horizontal's. The
// diagonal runs from the box's outer corner to the inner corner where the
// two band widths end, so it leans with the width ratio (3x+2y=700 on a
// 6px/4px corner) instead of standing at 45 degrees, and where the widths
// are equal every blend pixel is exactly half of each colour.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 21 December 2026 at 800x600. Every
// expected pixel below is the browser's: the equal-width blends are exact,
// and the fractional-coverage pixels of the 6px/4px and 4px/8px corners are
// held to 6/255 — the engine computes the pixel square's area exactly where
// the browser's rasterizer rounds its own coverage (measured 0–6 apart, the
// flat colours never moving).
//
// A corner whose two edges carry the same colour keeps the bands' paint,
// which already agrees with Chromium there (the `groove` probe: the tones
// are the engine's, and the straight edges differ from Chromium's by the
// separate open question of how `groove` lightens and darkens, recorded in
// the finding — this suite asserts the corner's placement against the
// straight edge's own tone, which is what the split decides).
TEST(the_corner_where_two_border_colours_meet_splits_diagonally) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color white(255, 255, 255, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:#ffffff}" +
                                     css + "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(white);
        bmp.render(list);
        return bmp;
    };
    // A colour within `tol` of `want` on every channel: Chromium's
    // rasterizer and the engine round fractional area coverage a few
    // thirty-seconds of a unit apart (measured 0–6 on these corners).
    auto near_colour = [&](Color got, Color want, int tol) {
        return std::abs(int(got.r) - int(want.r)) <= tol &&
               std::abs(int(got.g) - int(want.g)) <= tol &&
               std::abs(int(got.b) - int(want.b)) <= tol;
    };

    // --- Equal widths: every blend pixel is exactly half of each colour ----
    // An 80x60 border box at (20,20), 8px `#8800aa` on top/bottom/left and
    // `#ff8800` on the right. The top-right corner square is [92,100)x[20,28)
    // and the diagonal runs from the outer corner (100,20) to the inner
    // (92,28): x+y=120 through the pixel centres, so the eight pixels it
    // crosses are exactly 50% of each colour and the rest are one colour.
    {
        const BitmapRenderer bmp = render(
            "#a{position:absolute;left:20px;top:20px;width:80px;height:60px;box-sizing:border-box;"
            "border-top:8px solid #8800aa;border-right:8px solid #ff8800;"
            "border-bottom:8px solid #8800aa;border-left:8px solid #8800aa;background:#ffee88}",
            "<div id=a></div>");
        const Color top(136, 0, 170, 255);      // #8800aa
        const Color right(255, 136, 0, 255);     // #ff8800
        const Color blend(196, 68, 85, 255);     // half of the two
        for (int k = 0; k < 8; ++k)
            assert(near_colour(bmp.get_pixel(99 - k, 20 + k), blend, 4));
        assert(bmp.get_pixel(92, 20) == top);    // above-left of the line
        assert(bmp.get_pixel(92, 26) == top);
        assert(bmp.get_pixel(99, 21) == right);  // below-right of it
        assert(bmp.get_pixel(99, 27) == right);
        // The bottom-left corner's two edges are the same colour: no split,
        // the bands' paint stands (and matches Chromium).
        assert(bmp.get_pixel(24, 76) == top);
        assert(bmp.get_pixel(20, 72) == top);
    }

    // --- Unequal widths: the diagonal leans with the width ratio -----------
    // Top 6px `#cc2222`, right 4px `#2244aa` on an 80x60 border box at
    // (140,20). The corner square is [216,220)x[20,26) and the line from
    // (220,20) to (216,26) is 3x+2y=700: each blend pixel carries the area
    // of its square on each side, not half.
    {
        const BitmapRenderer bmp = render(
            "#b{position:absolute;left:140px;top:20px;width:80px;height:60px;box-sizing:border-box;"
            "border-top:6px solid #cc2222;border-right:4px solid #2244aa;"
            "border-bottom:6px solid #cc2222;border-left:6px solid #cc2222;background:#ffee88}",
            "<div id=b></div>");
        const Color top(204, 34, 34, 255);      // #cc2222
        const Color right(34, 68, 170, 255);     // #2244aa
        assert(near_colour(bmp.get_pixel(219, 20), Color(143, 46, 83, 255), 6));
        assert(near_colour(bmp.get_pixel(218, 21), Color(190, 37, 45, 255), 6));
        assert(near_colour(bmp.get_pixel(219, 21), Color(48, 65, 159, 255), 6));
        assert(near_colour(bmp.get_pixel(218, 22), Color(95, 56, 121, 255), 6));
        assert(near_colour(bmp.get_pixel(217, 23), Color(143, 46, 83, 255), 6));
        assert(near_colour(bmp.get_pixel(216, 24), Color(190, 37, 45, 255), 6));
        assert(near_colour(bmp.get_pixel(217, 24), Color(48, 65, 159, 255), 6));
        assert(near_colour(bmp.get_pixel(216, 25), Color(95, 56, 121, 255), 6));
        assert(bmp.get_pixel(216, 20) == top);   // the line's upper side
        assert(bmp.get_pixel(219, 25) == right); // its lower side
    }

    // --- Only two edges draw: the split still happens ----------------------
    // Top 6px `#cc2222` and right 6px `#2244aa`, bottom and left `none`
    // (their used widths are 0), on a border box at (500,20). The corner
    // square [574,580)x[20,26) is split like any other: the diagonal from
    // (580,20) to (574,26) crosses six pixels, each exactly half.
    {
        const BitmapRenderer bmp = render(
            "#e{position:absolute;left:500px;top:20px;width:80px;height:60px;box-sizing:border-box;"
            "border-top:6px solid #cc2222;border-right:6px solid #2244aa;"
            "border-bottom-style:none;border-left-style:none;background:#ffee88}",
            "<div id=e></div>");
        const Color top(204, 34, 34, 255);
        const Color right(34, 68, 170, 255);
        const Color blend(119, 51, 102, 255);    // half of the two
        for (int k = 0; k < 6; ++k)
            assert(near_colour(bmp.get_pixel(579 - k, 20 + k), blend, 4));
        assert(bmp.get_pixel(574, 20) == top);
        assert(bmp.get_pixel(579, 25) == right);
    }

    // --- Four colours, four corners (the probe Finding 1262 measured) ------
    // The four-colour page of Finding 1262: content box 80x60 at (20,20)
    // with 6px borders, so the border box is [20,112)x[20,92). Its four
    // corners split four ways: top-left `#cc2222`/`#2244aa`, top-right
    // `#cc2222`/`#ffcc00`, bottom-left `#00aa00`/`#2244aa`. The page
    // matched Chromium pixel for pixel after this phase (126 differing
    // pixels before, 72 after Phase 1302, 0 now).
    {
        const BitmapRenderer bmp = render(
            "#a{position:absolute;left:20px;top:20px;width:80px;height:60px;"
            "border-top:6px solid #cc2222;border-left:6px solid #2244aa;"
            "border-bottom:6px solid #00aa00;border-right:6px solid #ffcc00;background:#ffee88}",
            "<div id=a></div>");
        const Color red(204, 34, 34, 255);       // #cc2222 top
        const Color blue(34, 68, 170, 255);      // #2244aa left
        const Color green(0, 170, 0, 255);       // #00aa00 bottom
        // Top-left: the diagonal x=y from (20,20) to (26,26).
        const Color tl(119, 51, 102, 255);       // half red + blue
        for (int k = 0; k < 6; ++k)
            assert(near_colour(bmp.get_pixel(20 + k, 20 + k), tl, 4));
        assert(bmp.get_pixel(21, 20) == red);
        assert(bmp.get_pixel(20, 21) == blue);
        // Top-right: the diagonal from (112,20) to (106,26), x+y=132.
        const Color tr(230, 119, 17, 255);       // half red + #ffcc00
        for (int k = 0; k < 6; ++k)
            assert(near_colour(bmp.get_pixel(111 - k, 20 + k), tr, 4));
        assert(bmp.get_pixel(106, 20) == red);
        assert(bmp.get_pixel(111, 25) == Color(255, 204, 0, 255));
        // Bottom-left: the diagonal from (20,92) to (26,86), x+y=112.
        const Color bl(17, 119, 85, 255);        // half green + blue
        for (int k = 0; k < 6; ++k)
            assert(near_colour(bmp.get_pixel(20 + k, 91 - k), bl, 4));
        assert(bmp.get_pixel(20, 90) == blue);   // the line's upper-left side
        assert(bmp.get_pixel(21, 91) == green);  // its lower-right side
    }

    // --- `groove`: two tones from one colour, placed by the diagonal -------
    // The same-colour case: `border: 6px groove #777777` at (380,20). The
    // corner square's pixels take the tone of the edge whose half of the
    // diagonal they lie on — the top band's outer tone above the line even
    // where the left band's inner tone stands beside it, the left band's
    // outer tone below it. The values are the engine's own straight-edge
    // tones (how `groove` lightens/darkens differs from Chromium's and is a
    // separate open question); the placement is what the split decides, and
    // each corner pixel must equal the straight edge it continues.
    {
        const BitmapRenderer bmp = render(
            "#d{position:absolute;left:380px;top:20px;width:80px;height:60px;box-sizing:border-box;"
            "border:6px groove #777777;background:#ffee88}",
            "<div id=d></div>");
        const Color top_outer = bmp.get_pixel(420, 21);  // the top band's outer half
        const Color left_outer = bmp.get_pixel(381, 50); // the left band's outer half
        const Color left_inner = bmp.get_pixel(384, 50); // the left band's inner half
        assert(top_outer != left_inner);                 // the tones differ to place
        // Above the diagonal: the top band's tone, even in the left band's
        // columns — before the split the left band's inner tone stood here.
        assert(bmp.get_pixel(383, 20) == top_outer);
        assert(bmp.get_pixel(385, 22) == top_outer);
        // Below it: the left band's tone, even in the top band's rows.
        assert(bmp.get_pixel(381, 24) == left_outer);
        assert(bmp.get_pixel(384, 24) == left_inner);
        // Outside the square the bands are untouched: x=386 is past the left
        // band, so it carries the top band's inner tone down the column.
        assert(bmp.get_pixel(386, 24) == bmp.get_pixel(420, 24));
        assert(bmp.get_pixel(420, 24) != top_outer);     // the top band's inner half
    }

    // --- A transparent edge shows the page through its half ---------------
    // The corner pass composites each edge's tone over the background saved
    // before the bands painted, so a transparent edge leaves the page there
    // instead of the other edge's paint (the CSS triangle) or the
    // transparent-black hole a raw write punched (the landing review's two
    // cases, Chromium 158 measured on both).
    {
        // A transparent top over a 2%-red left: the left's half of the
        // diagonal is 2% red over the white page, the top's half the page.
        const BitmapRenderer bmp = render(
            "#a{position:absolute;left:20px;top:20px;width:120px;height:80px;box-sizing:border-box;"
            "border-top:20px solid transparent;border-left:20px solid rgba(255,0,0,0.02);"
            "border-bottom:20px solid transparent;border-right:20px solid transparent}",
            "<div id=a></div>");
        const Color page(255, 255, 255, 255);
        const Color red2(255, 250, 250, 255);   // 2% red over the page
        for (int y = 20; y < 40; ++y)
            for (int x = 20; x < 40; ++x)
                assert(!(bmp.get_pixel(x, y) == Color(0, 0, 0, 255)));
        assert(bmp.get_pixel(20, 39) == red2);  // the left's half
        assert(bmp.get_pixel(39, 20) == page);  // the top's half
        assert(near_colour(bmp.get_pixel(25, 25), Color(255, 253, 253, 255), 2));
    }
    {
        // The CSS triangle: transparent sides, red bottom. The corner
        // squares are the whole box, and each transparent side's half is
        // the page, not the red the bottom band painted over it.
        const BitmapRenderer bmp = render(
            "#b{position:absolute;left:200px;top:20px;width:0;height:0;"
            "border-left:20px solid transparent;border-right:20px solid transparent;"
            "border-bottom:30px solid #ff0000}",
            "<div id=b></div>");
        const Color page(255, 255, 255, 255);
        const Color red(255, 0, 0, 255);
        assert(bmp.get_pixel(190, 30) == page);  // the left's transparent half
        assert(bmp.get_pixel(210, 30) == page);  // the right's
        assert(bmp.get_pixel(195, 45) == page);
        assert(bmp.get_pixel(205, 45) == red);   // the bottom's half
        assert(bmp.get_pixel(215, 45) == red);
    }
}
