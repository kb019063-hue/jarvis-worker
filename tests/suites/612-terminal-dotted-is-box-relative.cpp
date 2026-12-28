// Phase 612, finding 612: the terminal backend's `dotted` (and `dashed`)
// pattern is fixed to the box, and `dotted` draws dots. The bitmap backend
// draws circles for `dotted` and starts its first dot at the box's edge, so
// the pattern is a property of the box. The terminal counted from the
// absolute column instead (`c % 2`), so the same box drew a different
// pattern depending on which column it happened to sit in, and the pattern
// shifted by a cell on every scroll; and it drew the box-drawing quadruple
// dash (┈) for `dotted`, which reads as dashes, so `dotted` and `dashed`
// were hard to tell apart in a terminal. Both now match the bitmap: the
// pattern counts from the box's edge, and `dotted` is a middle dot.
TEST(the_terminal_dotted_pattern_is_fixed_to_the_box) {
    using namespace litebird;

    // Strip the colour escapes and read the grid as text, as the other
    // terminal suites do.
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
    // One border command, rendered into a grid of `cols` by `rows` cells.
    auto render = [&](BorderStyle style, float x, float y, int cols, int rows) {
        DrawBorderCommand border;
        border.rect = Rect(x, y, 96.0f, 32.0f);
        border.width = EdgeSizes(2.0f);
        border.color = Color::red();
        border.styles = EdgeStyles(style);
        DisplayList list;
        list.add(border);
        TerminalRenderer renderer(cols, rows, 8.0f, 16.0f);
        return plain(renderer.to_ansi_string(list));
    };

    const std::string dot = "\xC2\xB7";        // · middle dot
    const std::string dash_h = "\xE2\x94\x84";  // ┄ dashed horizontal
    const std::string quad_h = "\xE2\x94\x88";  // ┈ quadruple dash (old dotted)

    // 1. `dotted` draws dots, not dash marks. A 96px-wide box in 8px cells
    //    is 12 cells across; its top edge is the corner, six dots, the
    //    corner. The old glyph does not appear.
    {
        const std::string text = render(BorderStyle::Dotted, 0.0f, 0.0f, 20, 4);
        const std::string top = row(text, 0);
        assert(top.find(dot) != std::string::npos);
        assert(top.find(quad_h) == std::string::npos);
        // Dots are separated by one empty cell: dot, space, dot.
        assert(top.find(dot + " " + dot) != std::string::npos);
    }

    // 2. `dashed` still draws dashes, and the two are now distinct.
    {
        const std::string text = render(BorderStyle::Dashed, 0.0f, 0.0f, 20, 4);
        const std::string top = row(text, 0);
        assert(top.find(dash_h) != std::string::npos);
        assert(top.find(dot) == std::string::npos);
    }

    // 3. The pattern is fixed to the box. The same border at an even column
    //    and at an odd one draws the same marks relative to its own corner:
    //    the first dot is one cell in from the corner in both, not shifted
    //    by the screen parity. Before, the odd-column box's first dot was
    //    two cells in.
    {
        const std::string even = render(BorderStyle::Dotted, 0.0f, 0.0f, 20, 4);
        const std::string odd = render(BorderStyle::Dotted, 8.0f, 0.0f, 20, 4);
        const std::string even_top = row(even, 0);
        const std::string odd_top = row(odd, 0);
        // Both begin with the corner and a dot one cell later.
        assert(even_top.rfind("+ " + dot, 0) == 0);
        assert(odd_top.rfind(" + " + dot, 0) == 0);
        // And the marks are the same count: the pattern did not gain or lose
        // a dot to the parity.
        const auto count = [](const std::string& s, const std::string& needle) {
            size_t n = 0, at = 0;
            while ((at = s.find(needle, at)) != std::string::npos) { ++n; at += needle.size(); }
            return n;
        };
        assert(count(even_top, dot) == count(odd_top, dot));
    }

    // 4. `dashed` is box-relative too, for the same reason.
    {
        const std::string even = render(BorderStyle::Dashed, 0.0f, 0.0f, 20, 4);
        const std::string odd = render(BorderStyle::Dashed, 8.0f, 0.0f, 20, 4);
        assert(row(even, 0).rfind("+ " + dash_h, 0) == 0);
        assert(row(odd, 0).rfind(" + " + dash_h, 0) == 0);
    }

    // 5. A `solid` border is untouched: a continuous line, no gaps. The box
    //    is 12 cells wide, so the top edge is ten dashes between its corners.
    {
        const std::string text = render(BorderStyle::Solid, 0.0f, 0.0f, 20, 4);
        const std::string top = row(text, 0);
        assert(top.find("+----------+") != std::string::npos);
        assert(top.find(dot) == std::string::npos);
    }
}
