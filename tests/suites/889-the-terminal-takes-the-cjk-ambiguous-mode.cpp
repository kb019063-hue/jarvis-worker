// Phase 889, finding 889: the terminal's CJK ambiguous-width mode is modelled.
//
// Phase 241 left East_Asian_Width `A` at one column — "the default most
// terminals use" — and said the CJK mode that makes them two "is a terminal
// setting, not a page property, and this renderer does not model terminal
// settings". It is a setting of the terminal this process draws to, and the
// process can be told which terminal that is: LITEBIRD_TERMINAL_AMBIGUOUS
// says it the way the clock and the CA file are said. The renderer now has
// the mode as a property (its constructor's last parameter, read from the
// environment when the caller does not say), and the ambiguous class takes
// two columns when the mode is on.
TEST(the_terminal_takes_the_cjk_ambiguous_mode) {
    using namespace litebird;

    // The environment is read at every construction, so this suite leaves it
    // as it found it for the suites that run after it (suites 242/492).
    struct EnvGuard {
        bool had;
        std::string saved;
        EnvGuard() {
            const char* value = std::getenv("LITEBIRD_TERMINAL_AMBIGUOUS");
            had = value != nullptr;
            if (value) saved = value;
            ::unsetenv("LITEBIRD_TERMINAL_AMBIGUOUS");
        }
        ~EnvGuard() {
            if (had) ::setenv("LITEBIRD_TERMINAL_AMBIGUOUS", saved.c_str(), 1);
            else ::unsetenv("LITEBIRD_TERMINAL_AMBIGUOUS");
        }
    } env_guard;

    // The setting is the environment's word: `wide` is the mode, anything
    // else, or nothing, is the default one-column mode.
    assert(!TerminalRenderer::ambiguous_wide_from_env());
    ::setenv("LITEBIRD_TERMINAL_AMBIGUOUS", "wide", 1);
    assert(TerminalRenderer::ambiguous_wide_from_env());
    ::setenv("LITEBIRD_TERMINAL_AMBIGUOUS", "1", 1);
    assert(!TerminalRenderer::ambiguous_wide_from_env());
    ::unsetenv("LITEBIRD_TERMINAL_AMBIGUOUS");

    const std::string pm = "\xC2\xB1";          // ± U+00B1, ambiguous
    const std::string omega = "\xCE\xA9";       // Ω U+03A9, ambiguous
    const std::string hi = "\xE6\x97\xA5";      // 日 U+65E5, wide
    const std::string joiner = "\xE2\x81\xA0";  // U+2060, zero
    const std::string mark = "\xCC\x81";        // U+0301, a mark, zero
    const std::string ghana = "\xF0\x9F\x87\xAC\xF0\x9F\x87\xAD";  // a flag pair

    // Narrow (the default): the ambiguous class is one column, the wide class
    // two, the zero class none, and the paired flag two as Phase 598 set it.
    assert(TerminalRenderer::cluster_width(pm) == 1);
    assert(TerminalRenderer::cluster_width(omega) == 1);
    assert(TerminalRenderer::cluster_width(hi) == 2);
    assert(TerminalRenderer::cluster_width(joiner) == 0);
    assert(TerminalRenderer::cluster_width(mark) == 0);
    assert(TerminalRenderer::cluster_width(ghana) == 2);

    // Wide: the ambiguous class takes two columns like the wide class. The
    // wide and zero classes and the paired flag answer the same either way —
    // only the ambiguous class moves.
    assert(TerminalRenderer::cluster_width(pm, true) == 2);
    assert(TerminalRenderer::cluster_width(omega, true) == 2);
    assert(TerminalRenderer::cluster_width(hi, true) == 2);
    assert(TerminalRenderer::cluster_width(joiner, true) == 0);
    assert(TerminalRenderer::cluster_width(mark, true) == 0);
    assert(TerminalRenderer::cluster_width(ghana, true) == 2);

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
    auto draw_row = [&](TerminalRenderer& renderer, const std::string& text) {
        DrawTextCommand command;
        command.position = Point(0, 0);
        command.text = text;
        command.color = Color::black();
        DisplayList list;
        list.add(command);
        return plain_first_row(renderer.to_ansi_string(list));
    };

    // The constructor's default reads the environment at each construction:
    // the same ±日 row is one column short with the ambiguous class narrow —
    // a blank at the end — and exactly full with it wide, where ± covers two
    // columns and 日 two.
    ::unsetenv("LITEBIRD_TERMINAL_AMBIGUOUS");
    TerminalRenderer narrow(4, 1, 10, 20);
    assert(draw_row(narrow, pm + hi) == pm + hi + " ");

    // Whole-cluster clipping (Phase 241) under both modes: ± does not fit in
    // the last column when it needs two, so it is dropped and the cell stays
    // blank; narrow, ± is one column and fits.
    TerminalRenderer narrow_clip(2, 1, 10, 20);
    assert(draw_row(narrow_clip, "A" + pm) == "A" + pm);

    ::setenv("LITEBIRD_TERMINAL_AMBIGUOUS", "wide", 1);
    TerminalRenderer wide(4, 1, 10, 20);
    assert(draw_row(wide, pm + hi) == pm + hi);
    TerminalRenderer wide_clip(2, 1, 10, 20);
    assert(draw_row(wide_clip, "A" + pm) == "A ");

    // The mode can also be given directly, without the environment.
    ::unsetenv("LITEBIRD_TERMINAL_AMBIGUOUS");
    TerminalRenderer explicit_wide(4, 1, 10, 20, true);
    assert(draw_row(explicit_wide, pm + hi) == pm + hi);
}
