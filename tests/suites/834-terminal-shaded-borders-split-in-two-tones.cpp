// Phase 834, finding 834: the terminal's `groove` and `ridge` were one shade
// block and `inset` and `outset` one heavy line in the edge's own colour, so
// the two members of each pair were indistinguishable on a terminal -- the
// bitmap keeps them apart by tone, and the row's clause said a one-cell border
// could not. It can: a cell carries a foreground *and* a background colour,
// so `groove`/`ridge` draw a half block -- the glyph's own half in the inner
// tone as the foreground, the background colour showing the outer half -- and
// the two members draw opposite tones from the same derivation the bitmap
// uses (halfway to black, halfway to white, dark side top/left). `inset` and
// `outset` keep their heavy lines, tinted per edge instead of in the edge's
// own colour, so `inset` is dark on top/left and `outset` light there, as the
// bitmap tints them. The tones are asserted through the ANSI stream the
// renderer answers, because that is what a terminal would show.
TEST(the_terminal_shaded_borders_split_into_two_tones) {
    using namespace litebird;

    // One parsed cell of the ANSI stream: its glyph and its two colours.
    struct AnsiCell {
        std::string glyph;
        int fg[3] = {0, 0, 0};
        int bg[3] = {0, 0, 0};
    };
    auto cells_of_row = [](const std::string& text, int n) {
        std::vector<AnsiCell> cells;
        // Walk to the start of row n: rows end with `\033[0m\n`.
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
    auto plain_row = [&](const std::string& text, int n) {
        std::string out;
        for (const AnsiCell& cell : cells_of_row(text, n)) out += cell.glyph;
        return out;
    };
    // A 96x32px box in 8x16px cells in a 20-column renderer: 12 border cells
    // (corners included) and 8 blank ones after them.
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
    auto color_is = [](const AnsiCell& cell, const int (&fg)[3], const int (&bg)[3]) {
        assert(cell.fg[0] == fg[0] && cell.fg[1] == fg[1] && cell.fg[2] == fg[2]);
        assert(cell.bg[0] == bg[0] && cell.bg[1] == bg[1] && cell.bg[2] == bg[2]);
    };
    // The bitmap's derivation, on `Color::red()`: halfway to black and to
    // white. The default cell colours are fg (220,220,220), bg (30,30,30);
    // the border's own colour is (255,0,0).
    const int dark[3] = {127, 0, 0};
    const int light[3] = {255, 127, 127};
    const int base[3] = {255, 0, 0};
    const int page[3] = {30, 30, 30};
    const std::string lower_half = "\xE2\x96\x84";  // ▄
    const std::string upper_half = "\xE2\x96\x80";  // ▀
    const std::string right_half = "\xE2\x96\x90";  // ▐
    const std::string left_half = "\xE2\x96\x8C";   // ▌

    // 1. `groove`'s top edge (the dark side): the outer, upper half of each
    //    border cell is the dark tone in the background, the inner, lower
    //    half the light tone in the foreground. Phase 850 splits the corners
    //    along the diagonal: interior triangle at the left, half blocks along
    //    the run, interior triangle at the right, the tones unchanged.
    {
        const std::vector<AnsiCell> row0 = cells_of_row(render(BorderStyle::Groove), 0);
        assert(row0.size() == 20);
        assert(row0[0].glyph == "\xE2\x97\xA3");  // ◢
        color_is(row0[0], light, dark);
        for (int i = 1; i < 11; ++i) {
            assert(row0[i].glyph == lower_half);
            color_is(row0[i], light, dark);
        }
        assert(row0[11].glyph == "\xE2\x97\xA2");  // ◣
        color_is(row0[11], light, dark);
    }

    // 2. `ridge` draws the same glyphs with the tones the other way round:
    //    outer light, inner dark. The pair is two tones apart now, where
    //    Phase 646 drew both as one shade.
    {
        const std::vector<AnsiCell> row0 = cells_of_row(render(BorderStyle::Ridge), 0);
        assert(row0.size() == 20);
        assert(row0[0].glyph == "\xE2\x97\xA3");  // ◢
        color_is(row0[0], dark, light);
        for (int i = 1; i < 11; ++i) {
            assert(row0[i].glyph == lower_half);
            color_is(row0[i], dark, light);
        }
        assert(row0[11].glyph == "\xE2\x97\xA2");  // ◣
        color_is(row0[11], dark, light);
        assert(render(BorderStyle::Groove) != render(BorderStyle::Ridge));
    }

    // 3. `groove`'s bottom edge is not the dark side: outer light, inner
    //    dark, and the glyph flips so the foreground still carries the inner
    //    (upper) half. The corners are the interior triangles, same tones.
    {
        const std::vector<AnsiCell> row1 = cells_of_row(render(BorderStyle::Groove), 1);
        assert(row1.size() == 20);
        assert(row1[0].glyph == "\xE2\x97\xA5");  // ◥
        color_is(row1[0], dark, light);
        for (int i = 1; i < 11; ++i) {
            assert(row1[i].glyph == upper_half);
            color_is(row1[i], dark, light);
        }
        assert(row1[11].glyph == "\xE2\x97\xA4");  // ◤
        color_is(row1[11], dark, light);
    }

    // 4. The vertical edges, on a box tall enough to have interior rows: a
    //    left edge (dark side) is `▐`, outer dark in the background and
    //    inner light in the foreground; a right edge is `▌`, the reverse.
    {
        DrawBorderCommand border;
        border.rect = Rect(0.0f, 0.0f, 96.0f, 96.0f);
        border.width = EdgeSizes(2.0f);
        border.color = Color::red();
        border.styles = EdgeStyles(BorderStyle::Groove);
        DisplayList list;
        list.add(border);
        TerminalRenderer renderer(20, 8, 8.0f, 16.0f);
        const std::string text = renderer.to_ansi_string(list);
        const std::vector<AnsiCell> interior = cells_of_row(text, 3);
        assert(interior.size() == 20);
        assert(interior[0].glyph == right_half);
        color_is(interior[0], light, dark);
        assert(interior[11].glyph == left_half);
        color_is(interior[11], dark, light);
        for (int i = 1; i < 11; ++i) assert(interior[i].glyph == " ");
    }

    // 5. `inset` and `outset` keep the heavy line and part ways by tone:
    //    `inset`'s top edge is dark, `outset`'s light, the background left
    //    as the page left it.
    {
        const std::vector<AnsiCell> inset = cells_of_row(render(BorderStyle::Inset), 0);
        const std::vector<AnsiCell> outset = cells_of_row(render(BorderStyle::Outset), 0);
        assert(inset.size() == 20 && outset.size() == 20);
        for (int i = 1; i < 11; ++i) {
            assert(inset[i].glyph == "\xE2\x94\x81");  // ━
            color_is(inset[i], dark, page);
            assert(outset[i].glyph == "\xE2\x94\x81");  // ━
            color_is(outset[i], light, page);
        }
        assert(inset.front().glyph == "\xE2\x94\x8F");  // ┏: both its halves take the dark tone
        color_is(inset.front(), dark, page);
        assert(inset[11].glyph == "\xE2\x97\xA4");  // ◤: mixed corner, Phase 850
        color_is(inset[11], dark, light);
        assert(outset.front().glyph == "\xE2\x94\x8F");  // ┏: both its halves take the light tone
        color_is(outset.front(), light, page);
        assert(outset[11].glyph == "\xE2\x97\xA4");  // ◤
        color_is(outset[11], light, dark);
        assert(render(BorderStyle::Inset) != render(BorderStyle::Outset));
        // The glyphs alone are still the same: only the tone separates them.
        assert(plain_row(render(BorderStyle::Inset), 0) == plain_row(render(BorderStyle::Outset), 0));
    }

    // 6. A corner takes the horizontal edge that owns it: `groove`'s top-left
    //    and top-right corners are the top edge's tones. Phase 850 splits
    //    them along the diagonal, so the glyphs are the interior triangles;
    //    suite 850 holds the whole corner map.
    {
        const std::vector<AnsiCell> row0 = cells_of_row(render(BorderStyle::Groove), 0);
        assert(row0[0].glyph == "\xE2\x97\xA3");  // ◢
        color_is(row0[0], light, dark);
        assert(row0[11].glyph == "\xE2\x97\xA2");  // ◣
        color_is(row0[11], light, dark);
    }

    // 7. `solid` is untouched: the edge's own colour, no tone of its own.
    {
        const std::vector<AnsiCell> solid = cells_of_row(render(BorderStyle::Solid), 0);
        assert(solid.size() == 20);
        assert(plain_row(render(BorderStyle::Solid), 0).rfind("+----------+", 0) == 0);
        for (int i = 0; i < 12; ++i) color_is(solid[i], base, page);
    }
}
