// Phase 628, finding 628: the terminal's cluster segmentation is the full
// UAX #29 Grapheme_Cluster_Break class table, and East_Asian_Width ambiguous
// characters take one column.
//
// The renderer used to decide what joins a cell from the character data it
// could see (combining marks, variation selectors, the zero-width joiner,
// skin-tone modifiers, regional-indicator parity). The full annex has more
// classes than that: a ZWJ lets an Extended_Pictographic follow it only when
// the joiner is itself glued to a preceding ExtPict (GB10), Hangul jamo join
// by their classes (GB11), a Prepend never breaks before what follows (GB9),
// and a Control breaks the cluster on both sides (GB4/GB5/GB6). A sequence
// that needs any of them was drawn as separate cells. The width tables gain
// the East_Asian_Width ambiguous class, listed at one column like the
// default, so the class is in the table rather than implicit in "everything
// else".
TEST(terminal_clusters_follow_the_full_uax29_classes) {
    using namespace litebird;

    const std::string family = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9"
                               "\xE2\x80\x8D\xF0\x9F\x91\xA7";  // family emoji
    const std::string lvt = "\xE1\x84\x80\xE1\x85\xA1\xE1\x86\xA8";  // L V T
    const std::string l = "\xE1\x84\x80";  // L
    // The expected streams, as strings: a hex escape eats the character after
    // it, so a literal that ends in one is split before a letter.
    const std::string a_zwj_b = "a\xE2\x80\x8D" "b";
    const std::string a_prepend_b = "a\xD8\x80" "b";
    const std::string cf_ab = "\xE2\x81\xA0" "ab";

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

    // GB8/GB10: the ZWJ emoji sequence is one cluster, and the pictograph
    // that starts it is wide, so the cluster takes two columns.
    assert(TerminalRenderer::cluster_width(family) == 2);
    assert(render(family, 5) == family + "   ");

    // GB10: a ZWJ joins what precedes it, but only an ExtPict follows a
    // joiner glued to an ExtPict. A plain letter after the joiner starts a
    // new cell, while the joiner itself stays with the letter before it.
    assert(TerminalRenderer::cluster_width("a\xE2\x80\x8D") == 1);
    assert(render("a\xE2\x80\x8D" "b", 5) == a_zwj_b + "   ");
    // A joiner at the start of the text is not glued to anything, so it does
    // not pull the pictograph after it into its cell.
    assert(render("\xE2\x80\x8D\xF0\x9F\x91\xA7", 5) == "\xE2\x80\x8D\xF0\x9F\x91\xA7  ");

    // GB11: L V T join into one cluster, T L does not. The jamo are wide, so
    // each cluster occupies two columns and the second one starts at column
    // two, not three.
    assert(TerminalRenderer::cluster_width(lvt) == 2);
    // The second cluster starts at column two: the first cluster's continuation
    // column is skipped in the stream, so the plain row is the two clusters
    // and the one blank column that is left.
    assert(render(lvt + l, 5) == lvt + l + " ");

    // GB9: U+0600 never breaks before what follows, so it joins the letter
    // after it while the letter before it stays a separate cell.
    assert(TerminalRenderer::cluster_width("\xD8\x80" "b") == 1);
    assert(render("a\xD8\x80" "b", 5) == a_prepend_b + "   ");

    // GB6: U+2060 is a Control. It breaks the cluster before and after
    // itself, and as a mark it takes no column of its own.
    assert(TerminalRenderer::cluster_width("\xE2\x81\xA0") == 0);
    assert(render("\xE2\x81\xA0" "ab", 5) == cf_ab + "  ");

    // East_Asian_Width ambiguous takes one column, like the default; the
    // wide character beside it takes two.
    assert(TerminalRenderer::cluster_width("\xC2\xB1") == 1);
    assert(render("\xC2\xB1\xE6\x97\xA5", 4) == "\xC2\xB1\xE6\x97\xA5 ");
}
