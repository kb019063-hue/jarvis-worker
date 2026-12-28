// Phase 1180, finding 1180: a real inline element's `url()` background
// picture was not painted at all. The layers travelled since Phase 1153 (the
// `collect_items` fold carries them into the fragments' merged style), but
// the painter had no way to name the inline box behind a fragment's merged
// style, so it could not reach the element's decoded images: a generated
// box's picture painted (Phase 1106, the images ride in the box's style) and
// a real `<span>`'s painted nothing, on any line, wrapped or not.
//
// The mend names the box. The fold that carries the layers also names, on
// each fragment, the enclosing inline box whose background the merged style
// carries (`InlineFragment::background_box`), and the painter paints the
// pictures over that box's band on the line, merged out of the fragments'
// content areas, positioned in the whole of them: a box that wraps starts
// each line's picture where the line before it ended, as though its lines
// stood one after another with no space between, and the second line's tile
// phase is carried by the first line's width. The tiler families (position,
// size, repeat, attachment, and the per-axis repeat pair the tiler prefers)
// travel with the layers, so a `no-repeat` stays one tile and a positioned
// layer stands where the position puts it. The picture paints over the
// fragments' padded border box: the top and bottom pads stand on every
// line's band — the bands of a wrapped padded span overlap there, and the
// later line paints over the earlier — while the start pad rides the box's
// first fragment and the end pad its last (the slice of the default
// `box-decoration-break: slice`), so a line break drops the pads between.
//
// The shared tiler gained the phase wrap it was missing, on blocks and
// inlines alike: a positioned `repeat` tile stands where the position puts
// it and the tiling runs both ways from it, so the band is covered however
// far in the positioned tile sits. Chromium 158 paints `repeat 8px 4px` on a
// 60px block from the box's own edge; the engine painted from (8, 4) and
// left the rows and columns before it bare.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 17 December 2026 at 800x600: the wrapped
// span, a positioned layer, a `no-repeat` layer and a padded span — single
// line and wrapped — match the browser's flat tile pixels exactly on the
// trial pages, and the engine-wide render diff over the 78 conformance
// pages loses nothing. Which face `monospace` resolves to is the host's —
// the engine walks the system font directories — so every position below is
// read off the render (the band's bounding box, scanned for the tile's own
// colours) and judged against the rule with the numbers the painter itself
// uses (`FontRenderer::instance()`, as suites 1106 and 1153 do), never
// against this host's pixel coordinates.
//
// Still open, and not asserted here: `background-clip: text` on a real
// inline paints the bare band where the browser paints the picture through
// the glyphs (docs/tasks/1180-a-real-inline-elements-background-clip-text-paints-the-bare-band.md);
// a tile origin the position arithmetic leaves on a fraction of a pixel —
// `background-position: 25% 75%` on a band 47.9px wide — antialiases at the
// tile's edges in the browser and snaps to whole pixels here, on blocks and
// inlines alike (docs/tasks/1180-a-tile-origin-on-a-fraction-of-a-pixel-snaps-where-chromium-antialiases.md).
TEST(a_real_inline_elements_url_picture_paints_its_band) {
    using namespace litebird;

    // The 8x8 PPM fixture: eight columns, one colour each, every row the
    // same — red green blue yellow cyan magenta orange purple. A pixel's
    // colour names the tile column it samples, so the phase is readable off
    // the render.
    const std::string uri = "data:image/x-portable-pixmap;base64,"
        "UDYKOCA4CjI1NQr/AAAA/wAAAP///wAA////AP//gACAAP//AAAA/wAAAP///wAA////AP//gACAAP//AAAA/wAAAP///wAA////AP//gACA"
        "AP//AAAA/wAAAP///wAA////AP//gACAAP//AAAA/wAAAP///wAA////AP//gACAAP//AAAA/wAAAP///wAA////AP//gACAAP//AAAA/wAA"
        "AP///wAA////AP//gACAAP//AAAA/wAAAP///wAA////AP//gACAAP//AAAA/wAAAP///wAA////AP//gACAAP8=";
    constexpr int kW = 200;
    constexpr int kH = 100;
    const Color page(1, 2, 3, 255);
    const Color palette[8] = {
        Color(255, 0, 0, 255),   Color(0, 255, 0, 255),   Color(0, 0, 255, 255),   Color(255, 255, 0, 255),
        Color(0, 255, 255, 255), Color(255, 0, 255, 255), Color(255, 128, 0, 255), Color(128, 0, 255, 255),
    };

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

    // The metrics the painter itself uses: `inline_content_area` asks the
    // same two numbers of the same face, and the fragments' widths are
    // `measure_text`'s, snapped to whole pixels where they are painted.
    FontRenderer& fonts = FontRenderer::instance();
    const auto [ascent, descent] = fonts.em_ascent_descent(16.0f, 400, "monospace", false, 5);
    const int content = static_cast<int>(std::lround(ascent)) + static_cast<int>(std::lround(descent));
    const float advance = fonts.measure_text("a", 16.0f, 400, "monospace", false, true);
    auto top_of = [&](int line_height) { return static_cast<int>(std::floor((line_height - content) / 2.0f)); };
    auto text_width = [&](const std::string& text) {
        return fonts.measure_text(text, 16.0f, 400, "monospace", false, true);
    };

    struct Box {
        int x0, x1, y0, y1;
        bool empty;
    };
    // The bounding box of everything the tile paints within the window: a
    // band that painted nothing answers an empty box outside the window,
    // which every assert rejects.
    auto scan_tile = [&](const BitmapRenderer& bmp, int wx0, int wx1, int wy0, int wy1) {
        Box box{wx1 + 1, wx0 - 1, wy1 + 1, wy0 - 1, true};
        for (int y = wy0; y <= wy1; ++y)
            for (int x = wx0; x <= wx1; ++x) {
                const Color c = bmp.get_pixel(x, y);
                bool tile = false;
                for (const Color& t : palette) tile = tile || c == t;
                if (tile) {
                    box.x0 = std::min(box.x0, x);
                    box.x1 = std::max(box.x1, x);
                    box.y0 = std::min(box.y0, y);
                    box.y1 = std::max(box.y1, y);
                    box.empty = false;
                }
            }
        return box;
    };
    auto is_tile = [&](const Color& c) {
        for (const Color& t : palette) if (c == t) return true;
        return false;
    };
    // The phase the band carries: a pixel's colour names the tile column it
    // samples — column `k` at the band's start (a `repeat` whose position is
    // `0`, the default), and `(k - position) mod 8` past the start where a
    // position pushed the first tile in. Whole-pixel columns only, which is
    // what the cases below hold.
    auto column_at = [&](int x, int band_x0, int pos_px) {
        return ((x - band_x0 - pos_px) % 8 + 8) % 8;
    };
    auto phase_at = [&](const BitmapRenderer& bmp, int x, int y) {
        const Color c = bmp.get_pixel(x, y);
        for (int k = 0; k < 8; ++k) if (c == palette[k]) return k;
        return -1;
    };

    // A single-line span's `url()` tile paints over the content area, one
    // picture over the band: the lines' width at the content area's rows,
    // phase 0 at the start and the same phase across the words (a picture
    // per fragment would restart at column 0 inside the band).
    {
        const int wp = static_cast<int>(std::lround(text_width("host")));
        const BitmapRenderer bmp = render(
            "span{background:url(" + uri + ") repeat;line-height:20px;font:16px monospace;color:transparent}",
            "<span>host</span>");
        const Box b = scan_tile(bmp, 0, kW - 1, 0, kH - 1);
        assert(!b.empty);
        assert(b.y1 - b.y0 + 1 == content);
        assert(b.x0 == 0);
        assert(b.x1 == wp - 1);
        const int mid = b.y0 + content / 2;
        for (int k = 0; k <= 7 && b.x0 + k <= b.x1; ++k)
            assert(phase_at(bmp, b.x0 + k, mid) == column_at(b.x0 + k, b.x0, 0));
        assert(bmp.get_pixel(b.x1 + 1, mid) == page);
        assert(bmp.get_pixel(0, b.y0 - 1) == page || top_of(20) == 0);
        assert(bmp.get_pixel(0, b.y1 + 1) == page || b.y1 + 1 == kH - 1);
    }

    // The core case of the task: a real span's `url()` tile paints over both
    // fragments' content areas, one picture over the whole strip. `ab cd ef
    // gh ij` in an 80px host breaks after as many words as fit; on this face
    // that is `ab cd ef` (77px) and `gh ij` (48px). The first band is the
    // line's own width at the content area's rows, phase 0 at its start and
    // the same phase across its words (one picture, not one per fragment);
    // the second band's phase is carried by the first band's width — where a
    // picture per line starts over at column 0.
    {
        const float host = 80.0f;
        int words = 0;
        while (words < 5 && (3.0f * (words + 1) - 1.0f) * advance <= host) ++words;
        // Both lines must fit, and the first must be the longer, for the
        // asserts below to be the model's.
        const bool two_lines = words >= 2 && words < 5 &&
                               (3.0f * (5 - words) - 1.0f) * advance <= host &&
                               (3.0f * words - 1.0f) * advance > (3.0f * (5 - words) - 1.0f) * advance;
        if (two_lines && top_of(20) >= 0) {
            const std::string first = words == 2 ? "ab cd" : words == 3 ? "ab cd ef" : "ab cd ef gh";
            const std::string second = words == 2 ? "ef gh ij" : words == 3 ? "gh ij" : "ij";
            const int w1p = static_cast<int>(std::lround(text_width(first)));
            const int w2p = static_cast<int>(std::lround(text_width(second)));
            const BitmapRenderer bmp = render(
                "body{width:80px}"
                "span{background:url(" + uri + ") repeat;line-height:20px;font:16px monospace;color:transparent}",
                "<span>ab cd ef gh ij</span>");
            const int line2_top = 20 + top_of(20);
            const Box b1 = scan_tile(bmp, 0, kW - 1, 0, line2_top - 1);
            assert(!b1.empty);
            assert(b1.y1 - b1.y0 + 1 == content);
            assert(b1.x0 == 0);
            assert(b1.x1 == w1p - 1);
            // The phase runs 0..7 across the band's first eight pixels and
            // keeps wrapping past the first word: a picture per fragment
            // restarts at column 0 inside the band.
            const int mid1 = b1.y0 + content / 2;
            for (int k = 0; k <= 7 && b1.x0 + k <= b1.x1; ++k)
                assert(phase_at(bmp, b1.x0 + k, mid1) == column_at(b1.x0 + k, b1.x0, 0));
            const int past = static_cast<int>(2 * advance) + 4;
            if (past + 8 <= w1p) assert(phase_at(bmp, b1.x0 + past, mid1) == column_at(b1.x0 + past, b1.x0, 0));
            assert(bmp.get_pixel(b1.x1 + 1, mid1) == page);
            assert(bmp.get_pixel(0, b1.y0 - 1) == page || top_of(20) == 0);
            assert(bmp.get_pixel(0, b1.y1 + 1) == page || b1.y1 + 1 == line2_top);
            // The second line: the content area's rows again, the line's own
            // width, and the phase the first line's width carried.
            const Box b2 = scan_tile(bmp, 0, kW - 1, line2_top, kH - 1);
            assert(!b2.empty);
            assert(b2.y1 - b2.y0 + 1 == content);
            assert(b2.x0 == 0);
            assert(b2.x1 == w2p - 1);
            const int carried = b1.x1 - b1.x0 + 1;
            const int mid2 = b2.y0 + content / 2;
            for (int k = 0; k <= 7 && b2.x0 + k <= b2.x1; ++k)
                assert(phase_at(bmp, b2.x0 + k, mid2) == (carried + k) % 8);
            assert(bmp.get_pixel(b2.x1 + 1, mid2) == page);
            assert(bmp.get_pixel(0, b2.y1 + 1) == page || b2.y1 + 1 == kH - 1);
        }
    }

    // `no-repeat` travels with the layers: one tile at the band's start, the
    // page bare past it. The merge used to carry only the repeat pair, while
    // the tiler reads the per-axis fold every style carries — the text's own
    // default `repeat repeat` won, and the tile ran across the whole band.
    // (The tile is the image's natural 8x8; it does not stretch to the band.)
    {
        const BitmapRenderer bmp = render(
            "span{background:url(" + uri + ") no-repeat;line-height:20px;font:16px monospace;color:transparent}",
            "<span>host host2</span>");
        const Box b = scan_tile(bmp, 0, kW - 1, 0, kH - 1);
        assert(!b.empty);
        assert(b.x1 - b.x0 + 1 == 8);
        assert(b.y1 - b.y0 + 1 == 8);
        assert(b.x0 == 0);
        const int mid = b.y0 + 4;
        for (int k = 0; k < 8; ++k) assert(phase_at(bmp, b.x0 + k, mid) == k);
        assert(bmp.get_pixel(b.x0 + 8, mid) == page);
        assert(bmp.get_pixel(0, b.y0 - 1) == page || b.y0 == 0);
        assert(bmp.get_pixel(0, b.y1 + 1) == page);
    }

    // A positioned `repeat` wraps its phase: `3px 0px` puts tile column 5 on
    // the band's first pixel and the band is still covered to its end — the
    // tiler used to start the tiles at the offset and leave the columns
    // before it bare.
    {
        const int wp = static_cast<int>(std::lround(text_width("host")));
        const BitmapRenderer bmp = render(
            "span{background:url(" + uri + ") repeat 3px 0px;line-height:20px;font:16px monospace;color:transparent}",
            "<span>host</span>");
        const Box b = scan_tile(bmp, 0, kW - 1, 0, kH - 1);
        assert(!b.empty);
        assert(b.y1 - b.y0 + 1 == content);
        assert(b.x0 == 0);
        assert(b.x1 == wp - 1);
        const int mid = b.y0 + content / 2;
        for (int k = 0; k <= 7 && b.x0 + k <= b.x1; ++k)
            assert(phase_at(bmp, b.x0 + k, mid) == column_at(b.x0 + k, b.x0, 3));
        assert(bmp.get_pixel(b.x1 + 1, mid) == page);
    }

    // The picture paints the padded border box: `padding: 4px 6px` on a
    // 28px line (enough leading to hold the top pad on this face) widens the
    // band to the text's width plus twelve across and the content area plus
    // eight down, the phase anchored at the box's own start — where a band
    // that ignored the padding paints the bare content area's rows.
    if (top_of(28) >= 4) {
        const BitmapRenderer bmp = render(
            "span{background:url(" + uri + ") repeat;padding:4px 6px;line-height:28px;font:16px monospace;color:transparent}",
            "<span>host</span>");
        const int wp = static_cast<int>(std::lround(text_width("host")));
        const Box b = scan_tile(bmp, 0, kW - 1, 0, kH - 1);
        assert(!b.empty);
        assert(b.x0 == 0);
        assert(b.x1 == wp + 11);
        // The band's top is the line box's half-leading above the content area
        // minus the box's top pad; it is font-metric dependent (it is `0` only
        // when the face's ascent + descent is exactly 20px, as in the face
        // this was written against). Express it the way the band's bottom is,
        // so the suite agrees on any monospace face, not only that one.
        assert(b.y0 == top_of(28) - 4);
        assert(b.y1 == top_of(28) + content + 3);
        assert(b.y1 - b.y0 + 1 == content + 8);
        const int mid = top_of(28) + content / 2;
        for (int k = 0; k < 8; ++k) assert(phase_at(bmp, b.x0 + k, mid) == k);
        // The top pad rows carry the same phase as the row below them.
        for (int k = 0; k < 8; ++k) assert(phase_at(bmp, b.x0 + k, b.y0) == k);
        assert(bmp.get_pixel(b.x1 + 1, mid) == page);
        assert(bmp.get_pixel(0, b.y1 + 1) == page);
    }

    // A wrapped padded span: the vertical pads stand on both lines' bands —
    // line 1's band runs four rows past its content area's end at line 1's
    // own width, into the rows line 2's band opens four rows above its own
    // content area — and the start pad rides line 1 only, the end pad line 2
    // only, so the first band is the wider. Line 2's phase is carried by
    // line 1's padded width.
    {
        const float host = 110.0f;
        int words = 0;
        while (words < 5 && (3.0f * (words + 1) - 1.0f) * advance + 6.0f <= host) ++words;
        const bool two_lines = words >= 2 && words < 5 &&
                               (3.0f * (5 - words) - 1.0f) * advance + 6.0f <= host;
        if (two_lines && words == 3 && top_of(28) >= 4) {
            const int w1p = static_cast<int>(std::lround(text_width("ab cd ef")));
            const int w2p = static_cast<int>(std::lround(text_width("gh ij")));
            const BitmapRenderer bmp = render(
                "body{width:110px}"
                "span{background:url(" + uri + ") repeat;padding:4px 6px;line-height:28px;font:16px monospace;color:transparent}",
                "<span>ab cd ef gh ij</span>");
            const int line2_top = 28 + top_of(28);
            // Line 1's band: the content rows plus the four pad rows below
            // them (the four above are clipped at the window's top on this
            // face), the line's width plus the start pad across. The scan
            // window stops before the row where line 2's band alone is
            // painted, so the box is line 1's own.
            const int line1_end = top_of(28) + content + 3;
            const Box b1 = scan_tile(bmp, 0, kW - 1, 0, line1_end);
            assert(!b1.empty);
            assert(b1.x0 == 0);
            // Line 1 is the box's first fragment (it carries the start pad)
            // but not its last (that is on line 2), so the slice drops the
            // end pad: the band is the text plus the start pad only.
            assert(b1.x1 == w1p + 5);
            // The pad rows below the content area stand at line 1's width:
            // line 2's band is narrower, so its top rows cannot have painted
            // the columns past it.
            const int below = top_of(28) + content + 2;
            assert(phase_at(bmp, b1.x1, below) == column_at(b1.x1, b1.x0, 0));
            assert(bmp.get_pixel(b1.x1 + 1, below) == page);
            // Line 2's band, scanned from the first row line 1's cannot
            // reach: the line's width plus the end pad across, the content
            // rows plus four pad rows below them, and the phase carried by
            // line 1's padded width.
            const int from = line1_end + 1;
            const Box b2 = scan_tile(bmp, 0, kW - 1, from, kH - 1);
            assert(!b2.empty);
            assert(b2.x0 == 0);
            // Line 2 is the box's last fragment, so it carries the end pad
            // and no start pad: the text plus the end pad only.
            assert(b2.x1 == w2p + 5);
            assert(b2.y1 == line2_top + content + 3);
            const int carried = b1.x1 - b1.x0 + 1;
            const int probe = std::min(line2_top + content / 2, kH - 1);
            if (probe >= from) {
                for (int k = 0; k <= 7 && b2.x0 + k <= b2.x1; ++k)
                    assert(phase_at(bmp, b2.x0 + k, probe) == (carried + k) % 8);
            }
            assert(bmp.get_pixel(b2.x1 + 1, std::min(probe, line2_top + content - 1)) == page);
            assert(bmp.get_pixel(0, b2.y1 + 1) == page || b2.y1 + 1 == kH - 1);
        }
    }

    // The tiler the inline path shares: a positioned `repeat` on a plain
    // block covers the box from its own edge — the phase wrap the blocks
    // were missing too. Without it, `8px 4px` left the first four rows and
    // the first eight columns of this box bare.
    {
        const BitmapRenderer bmp = render(
            "div{width:40px;height:30px;background:url(" + uri + ") repeat 8px 4px}", "<div></div>");
        const Box b = scan_tile(bmp, 0, 60, 0, 60);
        assert(!b.empty);
        assert(b.x0 == 0 && b.y0 == 0);
        assert(b.x1 == 39 && b.y1 == 29);
        assert(phase_at(bmp, 0, 0) == 0);
        assert(is_tile(bmp.get_pixel(0, 3)));
        assert(is_tile(bmp.get_pixel(39, 29)));
        // Nothing of the box is left bare: no page pixel inside it.
        bool bare = false;
        for (int y = 0; y < 30 && !bare; ++y)
            for (int x = 0; x < 40 && !bare; ++x)
                bare = bmp.get_pixel(x, y) == page;
        assert(!bare);
    }
}
