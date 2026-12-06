// Phase 646, finding 646: the terminal backend drew `groove`, `ridge`,
// `inset` and `outset` as `solid` -- the same `-`, `|` and `+` a solid border
// gets, so a page with a shaded border looked flat in a terminal. Each now has
// its own glyph. `groove` and `ridge` were one shade block, `░`, since a cell
// holds one glyph and could not show the bitmap's two tones; `inset` and
// `outset` are the heavy lines `━ ┃` and corners `┏ ┓ ┗ ┛`.
// Phase 834, finding 834, split the cell: `groove` and `ridge` are half blocks
// now, the foreground colour carrying the inner tone and the background the
// outer one, the two members of the pair drawing opposite ways. This suite
// keeps holding each style to its own glyph; the tones are suite 834's.
TEST(the_terminal_draws_shaded_borders_with_their_own_glyphs) {
    using namespace litebird;

    auto plain = [](const std::string& ansi) {
        std::string out;
        for (size_t i = 0; i < ansi.size();) {
            if (ansi[i] == '\033') {
                const size_t end = ansi.find('m', i + 2);
                if (end == std::string::npos) return out;
                i = end + 1;
            } else {
                out.push_back(ansi[i++]);
            }
        }
        return out;
    };
    auto row = [](const std::string& text, int n) {
        size_t start = 0;
        for (int i = 0; i < n; ++i) {
            const size_t nl = text.find('\n', start);
            if (nl == std::string::npos) return std::string();
            start = nl + 1;
        }
        const size_t nl = text.find('\n', start);
        return text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
    };
    // A 96x32px box in 8x16px cells: 12 columns by 2 rows, corners included.
    auto render = [&](BorderStyle style) {
        DrawBorderCommand border;
        border.rect = Rect(0.0f, 0.0f, 96.0f, 32.0f);
        border.width = EdgeSizes(2.0f);
        border.color = Color::red();
        border.styles = EdgeStyles(style);
        DisplayList list;
        list.add(border);
        TerminalRenderer renderer(20, 4, 8.0f, 16.0f);
        return plain(renderer.to_ansi_string(list));
    };
    auto repeat = [](const std::string& unit, int n) {
        std::string out;
        for (int i = 0; i < n; ++i) out += unit;
        return out;
    };

    const std::string shade = "\xE2\x96\x84";      // ▄ (the two-tone half block, Phase 834)
    const std::string heavy_h = "\xE2\x94\x81";    // ━
    const std::string heavy_v = "\xE2\x94\x83";    // ┃

    // 1. `groove` is the half block on every cell of its top edge.
    {
        const std::string text = render(BorderStyle::Groove);
        assert(row(text, 0).rfind(repeat(shade, 12), 0) == 0);
        assert(row(text, 0).find('-') == std::string::npos);
    }

    // 2. `ridge` draws the same half block as `groove` -- the glyph is one
    //    and the same; the two members of the pair keep apart by tone, which
    //    is Phase 834's suite to hold.
    {
        assert(row(render(BorderStyle::Ridge), 0).rfind(repeat(shade, 12), 0) == 0);
    }

    // 3. `inset` is the heavy line, corners included, on both rows.
    {
        const std::string text = render(BorderStyle::Inset);
        assert(row(text, 0).rfind("\xE2\x94\x8F" + repeat(heavy_h, 10) + "\xE2\x94\x93", 0) == 0);  // ┏ ━ ┓
        assert(row(text, 1).rfind("\xE2\x94\x97" + repeat(heavy_h, 10) + "\xE2\x94\x9B", 0) == 0);  // ┗ ━ ┛
        // Its side is the heavy vertical, checked on a taller box below.
    }

    // 4. `outset` draws the same heavy glyphs as `inset`.
    {
        assert(row(render(BorderStyle::Outset), 0).rfind("\xE2\x94\x8F" + repeat(heavy_h, 10) + "\xE2\x94\x93", 0) == 0);
    }

    // 5. The vertical side of `inset` is the heavy vertical, on a box tall
    //    enough to have interior rows (6 rows of 16px).
    {
        DrawBorderCommand border;
        border.rect = Rect(0.0f, 0.0f, 96.0f, 96.0f);
        border.width = EdgeSizes(2.0f);
        border.color = Color::red();
        border.styles = EdgeStyles(BorderStyle::Inset);
        DisplayList list;
        list.add(border);
        TerminalRenderer renderer(20, 8, 8.0f, 16.0f);
        const std::string text = plain(renderer.to_ansi_string(list));
        assert(row(text, 2).rfind(heavy_v, 0) == 0);
    }

    // 6. `groove`, `inset` and `solid` are three different edges on screen,
    //    and `solid` is untouched: `+----------+`.
    {
        const std::string solid = render(BorderStyle::Solid);
        assert(row(solid, 0).rfind("+----------+", 0) == 0);
        assert(row(render(BorderStyle::Groove), 0) != row(solid, 0));
        assert(row(render(BorderStyle::Inset), 0) != row(solid, 0));
    }
}
