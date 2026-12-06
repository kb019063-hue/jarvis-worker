// Phase 866, finding 866: the shell painted the focus ring into the grid
// before it ran the page's commands, so the ring's marks -- the amber
// foreground and the bold on each ringed cell -- were overwritten by any
// text or background the focused element itself painted there, and the ring
// showed only where the element had no ink. The renderer's halves are split
// now (execute, then draw_focus_ring, then serialize), so the ring lands on
// top: every cell it rings keeps what the page drew there and carries the
// amber bold marks as well. A ringed cell with no ink paints the marks over
// the page background, as it always did.
TEST(the_focus_ring_survives_the_content_it_rings) {
    using namespace litebird;

    // One parsed cell of the ANSI stream: its glyph, its colours, its bold.
    struct AnsiCell {
        std::string glyph;
        int fg[3] = {0, 0, 0};
        int bg[3] = {0, 0, 0};
        bool bold = false;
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
            if (text.compare(at, 4, "\033[1m") == 0) { cell.bold = true; at += 4; }
            while (at < text.size() && text[at] != '\033') cell.glyph.push_back(text[at++]);
            if (text.compare(at, 5, "\033[22m") == 0) at += 5;
            cells.push_back(cell);
        }
        return cells;
    };
    const int amber[3] = {245, 158, 11};
    const int page[3] = {30, 30, 30};
    const int ink[3] = {15, 23, 42};

    // A page: a red band two rows tall with the word `link` in it, dark on
    // the band and dark on the page beside it.
    DisplayList list;
    DrawRectCommand band;
    band.rect = Rect(0.0f, 0.0f, 120.0f, 40.0f);
    band.color = Color::red();
    list.add(band);
    DrawTextCommand text;
    text.position = Point(8.0f, 6.0f);
    text.text = "link";
    text.color = Color(15, 23, 42);
    text.font_size = 16.0f;
    list.add(text);

    TerminalRenderer renderer(16, 4, 10.0f, 20.0f);
    renderer.execute(list);
    // The ring circles the band and reaches past it by two columns: rows 0
    // and 1 (40px is row 1's bottom, exclusive), columns 0 through 13, so
    // the ring passes over the band's ink and over the bare page both.
    renderer.draw_focus_ring(Rect(0.0f, 0.0f, 140.0f, 40.0f));
    const std::string frame = renderer.to_ansi_string();

    // The first ringed cell carries the page's own ink *and* the marks: the
    // band's red is in the background, the ring's amber and bold in the
    // foreground. Painted before the content, this cell was red with no
    // amber anywhere -- the recorded failure.
    {
        const std::vector<AnsiCell> row0 = cells_of_row(frame, 0);
        assert(row0.size() == 16);
        assert(row0[0].bold);
        assert(row0[0].fg[0] == amber[0] && row0[0].fg[1] == amber[1] && row0[0].fg[2] == amber[2]);
        assert(row0[0].bg[0] == 255 && row0[0].bg[1] == 0 && row0[0].bg[2] == 0);
    }

    // The word `link` keeps its glyphs under the ring: a ringed text cell is
    // the text's glyph with the ring's amber bold foreground over the band.
    {
        const std::vector<AnsiCell> row0 = cells_of_row(frame, 0);
        bool saw_link_glyph = false;
        for (int i = 0; i < 12; ++i) {
            if (row0[i].glyph == "l") {
                saw_link_glyph = true;
                assert(row0[i].bold);
                assert(row0[i].fg[0] == amber[0] && row0[i].fg[1] == amber[1]);
                assert(row0[i].bg[0] == 255 && row0[i].bg[1] == 0 && row0[i].bg[2] == 0);
                break;
            }
        }
        assert(saw_link_glyph);
    }

    // A ringed cell off the band keeps the page background and takes the
    // marks: the ring paints wherever it passes, on ink or off it.
    {
        const std::vector<AnsiCell> row0 = cells_of_row(frame, 0);
        const AnsiCell& last = row0[13];
        assert(last.bold);
        assert(last.fg[0] == amber[0] && last.fg[1] == amber[1] && last.fg[2] == amber[2]);
        assert(last.bg[0] == page[0] && last.bg[1] == page[1] && last.bg[2] == page[2]);
    }

    // The control, and the recorded failure reproduced by order: the same
    // page rendered with the ring painted first -- the only order the shell
    // had. The text the element itself paints takes its cell back: its
    // glyph is there, but in the text's own colour and weight, with no ring
    // mark on it -- the ring showed only where the element had no ink. (A
    // background-only command keeps the buried ring's foreground, which is
    // why the word is the witness this control reads.)
    {
        TerminalRenderer under(16, 4, 10.0f, 20.0f);
        under.draw_focus_ring(Rect(0.0f, 0.0f, 140.0f, 40.0f));
        const std::string buried = under.to_ansi_string(list);
        const std::vector<AnsiCell> row0 = cells_of_row(buried, 0);
        bool saw_link_glyph = false;
        for (int i = 0; i < 14; ++i) {
            if (row0[i].glyph == "l") {
                saw_link_glyph = true;
                assert(!row0[i].bold);
                assert(row0[i].fg[0] == ink[0] && row0[i].fg[1] == ink[1] && row0[i].fg[2] == ink[2]);
                break;
            }
        }
        assert(saw_link_glyph);
    }
}
