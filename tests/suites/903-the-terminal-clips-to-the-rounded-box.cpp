// Phase 903, finding 903: a clip's corner radius reaches the cell grid.
//
// `PushClipCommand` has carried a `border_radius` since finding 156, and the
// bitmap renderer has clipped to the rounded box since then: `clip_coverage`
// asks a signed distance per pixel. The terminal renderer read the rectangle
// alone, so an `overflow: hidden` box with rounded corners kept the corner
// ink in the terminal that the pixels clip away -- one display list, two
// answers. This suite holds the two halves of the fix:
//
//  - a cell survives when any of its pixels does, so the corner cells the
//    curve takes whole are blank and the cells beside them are not;
//  - a clip with no radius paints its whole rectangle, which is what every
//    case before this phase expected, so the fix is the curve and not the
//    clipping.
TEST(the_terminal_clips_to_the_rounded_box) {
    using namespace litebird;

    // The background colour of the cell at (col, row), read out of the
    // public ANSI stream: every cell is one `\x1b[38;2;...` foreground
    // prefix followed by its own `\x1b[48;2;...` background prefix, so the
    // cells of a row are the chunks between the foreground prefixes.
    auto cell_background = [](const std::string& ansi, int col, int row) {
        size_t at = 0;
        for (int r = 0; r < row; ++r) {
            at = ansi.find('\n', at);
            assert(at != std::string::npos);
            ++at;
        }
        for (int c = 0; c <= col; ++c) {
            const size_t cell = ansi.find("\x1b[38;2;", at);
            assert(cell != std::string::npos);
            const size_t next = ansi.find("\x1b[38;2;", cell + 1);
            const size_t end = next == std::string::npos ? ansi.size() : next;
            const size_t bg = ansi.find("\x1b[48;2;", cell);
            assert(bg != std::string::npos && bg < end);
            const size_t open = bg + 7;
            const size_t close = ansi.find('m', open);
            assert(close != std::string::npos);
            int rgb[3] = {0, 0, 0};
            size_t part = open;
            for (int i = 0; i < 3; ++i) {
                const size_t semi = ansi.find(';', part);
                const size_t stop = semi == std::string::npos || semi > close ? close : semi;
                rgb[i] = std::stoi(ansi.substr(part, stop - part));
                part = stop + 1;
            }
            if (c == col) return std::make_tuple(rgb[0], rgb[1], rgb[2]);
            at = cell + 1;
        }
        return std::make_tuple(0, 0, 0);
    };
    const auto red = std::make_tuple(255, 0, 0);

    // Phase 903's fixture, drawn through the same command a page's rounded
    // `overflow: hidden` box produces: a 200x200 clip with an 80px radius
    // over the whole viewport, then a fill that covers everything.
    auto render = [](float radius) {
        DisplayList list;
        list.add(DrawCanvasCommand{Color::white()});
        PushClipCommand clip{Rect(0, 0, 200, 200)};
        clip.border_radius = radius;
        list.add(clip);
        list.add(DrawRectCommand{Rect(0, 0, 50, 80), Color::red()});
        list.add(PopClipCommand{});
        TerminalRenderer renderer(5, 4, 10, 20);
        return renderer.to_ansi_string(list);
    };

    // A cell is whole or absent, so the question is whether any of its pixels
    // survives. The bend passes (2,0) by two pixels and (0,1) by one, so it
    // takes (0,0), (1,0) and (0,1) whole: those three are blank, and every
    // cell on or right of column 2 in the top row, or below row 0 in the
    // left column, is painted. A renderer that read the bounding rectangle
    // painted all twenty (finding 903).
    const std::string rounded = render(80.0f);
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 5; ++col) {
            const bool blank = (row == 0 && col < 2) || (row == 1 && col == 0);
            if (blank) {
                assert(cell_background(rounded, col, row) != red);
            } else {
                assert(cell_background(rounded, col, row) == red);
            }
        }
    }

    // The control: the same box with no radius paints its rectangle whole.
    // If this ever goes red, the clipping changed, not the curve.
    const std::string straight = render(0.0f);
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 5; ++col) {
            assert(cell_background(straight, col, row) == red);
        }
    }

    // A radius smaller than a cell changes nothing on this grid: an 8px
    // corner is inside the corner cell, whose pixels mostly survive. The
    // rule is the pixels', not a radius threshold of the renderer's own.
    const std::string small = render(8.0f);
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 5; ++col) {
            assert(cell_background(small, col, row) == red);
        }
    }
}
