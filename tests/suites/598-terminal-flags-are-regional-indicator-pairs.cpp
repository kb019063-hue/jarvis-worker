// Phase 598, finding 598: regional indicators pair into flag grapheme cells.
//
// UAX #29 GB12/GB13 pair a run of Regional_Indicator characters by parity:
// RI RI / RI RI, rather than drawing each indicator as a separate cell or
// joining an unlimited run. A completed flag occupies two terminal columns,
// even though an individual regional indicator is narrow in the width table.
TEST(terminal_flags_are_regional_indicator_pairs) {
    using namespace litebird;

    const std::string ghana = "\xF0\x9F\x87\xAC\xF0\x9F\x87\xAD";
    const std::string united_states = "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8";
    const std::string regional_g = "\xF0\x9F\x87\xAC";

    // Each indicator alone uses one column; the pair is one flag grapheme and
    // uses two. The generated East Asian width table cannot infer the latter
    // from either code point in isolation.
    assert(TerminalRenderer::cluster_width(regional_g) == 1);
    assert(TerminalRenderer::cluster_width(ghana) == 2);
    assert(TerminalRenderer::cluster_width(united_states) == 2);
    const std::string wide_variant = "\xE6\x97\xA5\xEF\xB8\x8F"; // 日 + VS16
    assert(TerminalRenderer::cluster_width(wide_variant) == 2);

    auto plain_first_row = [](const std::string& ansi) {
        const size_t newline = ansi.find('\n');
        const std::string row = ansi.substr(0, newline);
        std::string plain;
        for (size_t at = 0; at < row.size();) {
            if (row[at] == '\033') {
                const size_t end = row.find('m', at + 1);
                assert(end != std::string::npos);
                at = end + 1;
            } else {
                plain.push_back(row[at++]);
            }
        }
        return plain;
    };
    auto render = [&](const std::string& text, int columns, float x = 0.0f) {
        DrawTextCommand command;
        command.position = Point(x, 0);
        command.text = text;
        command.color = Color::black();
        DisplayList list;
        list.add(command);
        TerminalRenderer renderer(columns, 1, 10, 20);
        return plain_first_row(renderer.to_ansi_string(list));
    };

    // The parser advances by the completed cluster's width, not by whichever
    // extension it examined last. A variation selector must not turn the wide
    // 日 into a one-column advance and hide the X in its continuation column.
    assert(render(wide_variant + "X", 3) == wide_variant + "X");

    // Four regional indicators are two flags. In a three-column viewport the
    // first flag fits and the second is dropped whole, leaving one blank. A
    // code-point-at-a-time renderer instead prints three individual indicators.
    assert(render(ghana + united_states, 3) == ghana + " ");

    // A flag beginning in the last column is not split. Its measured width also
    // puts the following X beyond the edge; before this phase the first
    // indicator alone occupied the final column.
    assert(render("ABCD" + ghana + "X", 5) == "ABCD ");

    // Clipping at the left edge makes the same all-or-nothing decision. The
    // offscreen flag still advances two columns, so X lands in column one.
    assert(render(ghana + "X", 5, -10) == " X   ");
}
