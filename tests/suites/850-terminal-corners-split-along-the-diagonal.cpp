// Phase 850, finding 850: a terminal corner split with its horizontal edge
// -- a half block (or a box glyph) with the owning edge's tones laid out
// horizontally -- where the bitmap divides the corner along the diagonal
// between the two edges and hands each half the tone of the edge that
// continues there (Phase 597's miter join). The corner now splits along that
// diagonal: a `groove`/`ridge` corner draws the triangle whose painted half
// faces the box's interior, carrying the owning edge's inner tone in the
// foreground and its outer tone in the background; a mixed `inset`/`outset`
// corner draws the triangle whose painted half is the horizontal edge's, with
// the vertical edge's tone in the background; corners whose two halves would
// take the same tone keep the box glyph ┏ ┓ ┗ ┛, foreground-only ink. One
// cell still holds two colours, not the bitmap corner's four (each half of a
// two-tone band is itself two-tone): the owning edge's pair is the one shown,
// which is the compromise the phase records.
TEST(a_terminal_corner_splits_along_the_diagonal) {
    using namespace litebird;

    // One parsed cell of the ANSI stream: its glyph and its two colours.
    struct AnsiCell {
        std::string glyph;
        int fg[3] = {0, 0, 0};
        int bg[3] = {0, 0, 0};
    };
    auto cells_of_row = [](const std::string& text, int n) {
        std::vector<AnsiCell> cells;
        size_t at = 0;
        for (int i = 0; i < n; ++i) {
            const size_t nl = text.find('\n', at);
            if (nl == std::string::npos) return cells;
            at = nl + 1;
        }
        auto number = [&](int& out) {
            out = 0;
            while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
                out = out * 10 + (text[at] - '0');
                ++at;
            }
        };
        auto expect = [&](const char* what) {
            const size_t len = std::strlen(what);
            assert(text.compare(at, len, what) == 0);
            at += len;
        };
        while (at < text.size() && text[at] == '\033') {
            if (text.compare(at, 4, "\033[0m") == 0) break;  // the row's end
            expect("\033[38;2;");
            AnsiCell cell;
            number(cell.fg[0]);
            expect(";");
            number(cell.fg[1]);
            expect(";");
            number(cell.fg[2]);
            expect("m\033[48;2;");
            number(cell.bg[0]);
            expect(";");
            number(cell.bg[1]);
            expect(";");
            number(cell.bg[2]);
            expect("m");
            if (text.compare(at, 4, "\033[1m") == 0) at += 4;
            while (at < text.size() && text[at] != '\033') cell.glyph.push_back(text[at++]);
            if (text.compare(at, 6, "\033[22m") == 0) at += 6;
            cells.push_back(cell);
        }
        return cells;
    };
    // A 96x32px red box in 8x16px cells: rows 0 and 1 are the top and bottom
    // edges, columns 0 and 11 their corners.
    auto render = [&](BorderStyle style) {
        DrawBorderCommand border;
        border.rect = Rect(0.0f, 0.0f, 96.0f, 32.0f);
        border.width = EdgeSizes(2.0f);
        border.color = Color::red();
        border.styles = EdgeStyles(style);
        DisplayList list;
        list.add(border);
        TerminalRenderer renderer(20, 4, 8.0f, 16.0f);
        return renderer.to_ansi_string(list);
    };
    auto corner = [&](BorderStyle style, int row, int col) {
        const std::vector<AnsiCell> cells = cells_of_row(render(style), row);
        assert(cells.size() == 20);
        return cells[col];
    };
    auto color_is = [](const AnsiCell& cell, const int (&fg)[3], const int (&bg)[3]) {
        assert(cell.fg[0] == fg[0] && cell.fg[1] == fg[1] && cell.fg[2] == fg[2]);
        assert(cell.bg[0] == bg[0] && cell.bg[1] == bg[1] && cell.bg[2] == bg[2]);
    };
    // The bitmap's tones on `Color::red()`, and the page's own cell colours.
    const int dark[3] = {127, 0, 0};
    const int light[3] = {255, 127, 127};
    const int page[3] = {30, 30, 30};
    const std::string tr_interior = "\xE2\x97\xA3";  // ◢ lower right: a top-left corner's interior
    const std::string tl_interior = "\xE2\x97\xA2";  // ◣ lower left: a top-right corner's interior
    const std::string br_interior = "\xE2\x97\xA5";  // ◥ upper right: a bottom-left corner's interior
    const std::string bl_interior = "\xE2\x97\xA4";  // ◤ upper left: a bottom-right corner's interior
    const std::string h_open = "\xE2\x97\xA5";       // ◥ upper right: a top-left corner's horizontal half
    const std::string h_close_top = "\xE2\x97\xA4";  // ◤ upper left: a top-right corner's horizontal half
    const std::string h_open_bottom = "\xE2\x97\xA3";  // ◢ lower right: a bottom-left corner's horizontal half
    const std::string box_tl = "\xE2\x94\x8F";       // ┏
    const std::string box_tr = "\xE2\x94\x93";       // ┓
    const std::string box_bl = "\xE2\x94\x97";       // ┗
    const std::string box_br = "\xE2\x94\x9B";       // ┛

    // 1. `groove`: every corner is the interior triangle of its cell, the
    //    owning edge's inner tone in the foreground and its outer tone in the
    //    background. Top and left own a dark side, bottom and right a light
    //    one.
    {
        const AnsiCell tl = corner(BorderStyle::Groove, 0, 0);
        assert(tl.glyph == tr_interior);
        color_is(tl, light, dark);
        const AnsiCell tr = corner(BorderStyle::Groove, 0, 11);
        assert(tr.glyph == tl_interior);
        color_is(tr, light, dark);
        const AnsiCell bl = corner(BorderStyle::Groove, 1, 0);
        assert(bl.glyph == br_interior);
        color_is(bl, dark, light);
        const AnsiCell br = corner(BorderStyle::Groove, 1, 11);
        assert(br.glyph == bl_interior);
        color_is(br, dark, light);
    }

    // 2. `ridge` draws the same four triangles with every tone the other way
    //    round.
    {
        const AnsiCell tl = corner(BorderStyle::Ridge, 0, 0);
        assert(tl.glyph == tr_interior);
        color_is(tl, dark, light);
        const AnsiCell tr = corner(BorderStyle::Ridge, 0, 11);
        assert(tr.glyph == tl_interior);
        color_is(tr, dark, light);
        const AnsiCell bl = corner(BorderStyle::Ridge, 1, 0);
        assert(bl.glyph == br_interior);
        color_is(bl, light, dark);
        const AnsiCell br = corner(BorderStyle::Ridge, 1, 11);
        assert(br.glyph == bl_interior);
        color_is(br, light, dark);
        assert(render(BorderStyle::Groove) != render(BorderStyle::Ridge));
    }

    // 3. `inset`: the top-left and bottom-right corners take the dark tone on
    //    both of their halves, so they keep the box glyph and foreground-only
    //    ink; the mixed corners split along the diagonal, the horizontal
    //    edge's tone in the painted half and the vertical edge's in the
    //    background.
    {
        const AnsiCell tl = corner(BorderStyle::Inset, 0, 0);
        assert(tl.glyph == box_tl);
        color_is(tl, dark, page);
        const AnsiCell tr = corner(BorderStyle::Inset, 0, 11);
        assert(tr.glyph == h_close_top);
        color_is(tr, dark, light);
        const AnsiCell bl = corner(BorderStyle::Inset, 1, 0);
        assert(bl.glyph == h_open_bottom);
        color_is(bl, light, dark);
        const AnsiCell br = corner(BorderStyle::Inset, 1, 11);
        assert(br.glyph == box_br);
        color_is(br, light, page);
    }

    // 4. `outset`: the same map with the tones reversed -- its top-left and
    //    bottom-right are the light pair, its mixed corners light over dark.
    {
        const AnsiCell tl = corner(BorderStyle::Outset, 0, 0);
        assert(tl.glyph == box_tl);
        color_is(tl, light, page);
        const AnsiCell tr = corner(BorderStyle::Outset, 0, 11);
        assert(tr.glyph == h_close_top);
        color_is(tr, light, dark);
        const AnsiCell bl = corner(BorderStyle::Outset, 1, 0);
        assert(bl.glyph == h_open_bottom);
        color_is(bl, dark, light);
        const AnsiCell br = corner(BorderStyle::Outset, 1, 11);
        assert(br.glyph == box_br);
        color_is(br, dark, page);
        assert(render(BorderStyle::Inset) != render(BorderStyle::Outset));
    }

    // 5. `solid` and `double` keep the glyphs they always had, and `solid`'s
    //    corners stay in the edge's own colour over the page -- no tone.
    {
        const int base[3] = {255, 0, 0};
        const AnsiCell solid_tl = corner(BorderStyle::Solid, 0, 0);
        assert(solid_tl.glyph == "+");
        color_is(solid_tl, base, page);
        assert(corner(BorderStyle::Solid, 0, 11).glyph == "+");
        assert(corner(BorderStyle::Solid, 1, 0).glyph == "+");
        assert(corner(BorderStyle::Solid, 1, 11).glyph == "+");
        assert(corner(BorderStyle::Double, 0, 0).glyph == "\xE2\x95\x94");  // ╔
        assert(corner(BorderStyle::Double, 0, 11).glyph == "\xE2\x95\x97");  // ╗
        assert(corner(BorderStyle::Double, 1, 0).glyph == "\xE2\x95\x9A");  // ╚
        assert(corner(BorderStyle::Double, 1, 11).glyph == "\xE2\x95\x9D");  // ╝
    }
}
