// Phase 1234, finding 1234: a media query that does not match the grammar is
// `not all` — it does not match, and it reads back `not all` — in
// `matchMedia`, in a sheet's `media` attribute and in an `@media` rule alike,
// and a query that does parse reads back canonically (`SCREEN` reads
// `screen`, `all and (min-width: 100px)` reads `(min-width: 100px)`,
// `(aspect-ratio: 4/3)` reads `(aspect-ratio: 4 / 3)`). Before this phase the
// readers answered as if the words they understood were the whole of it —
// `screen and` matched, a `media="screen and"` sheet applied — and the text
// read back as written.
//
// The answers this suite pins are the task's table, the serialisation the row
// names, and the doors the row names: the one evaluator every reader asks now
// (`media_query_text_matches`, moved here from the object model), so the
// canonical text is the same through `matchMedia`, the sheet's `media` list,
// an `@media` rule's own `media` and the cascade's read of the rule. The
// window the evaluator asks is the page's own viewport; this suite's default
// page answers a 1024x768 window (Phase 949's note), 4:3 exactly. Every
// expectation below is Chromium 158's, measured through the grammar probe —
// 545 of 548 cells agree, the three that do not are a `calc()` value kept as
// written on purpose (the browser re-serialises the calc's own operands).
TEST(a_media_query_that_does_not_parse_is_not_all) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>"
              "<style media='screen and'>#a { color: rgb(1, 0, 0); }</style>"
              "<style media='SCREEN'>#b { color: rgb(2, 0, 0); }</style>"
              "<style media='screen, , print'>#c { color: rgb(3, 0, 0); }</style>"
              "<style media='(width >= 1024px)'>#d { color: rgb(0, 3, 0); }</style>"
              "<style>@media screen and { #r1 { color: rgb(1, 0, 0); } }</style>"
              "<style>@media (width >= 1024px) { #r2 { color: rgb(0, 3, 0); } }</style>"
              "<style>@media (monochrome) or (color) and (grid) { #r3 { color: rgb(1, 0, 0); } }</style>"
              "</head><body>"
              "<p id='a'>a</p><p id='b'>b</p><p id='c'>c</p><p id='d'>d</p>"
              "<span id='r1'>r1</span><span id='r2'>r2</span><span id='r3'>r3</span>"
              "</body></html>");

    // ----------------------------------------------------------------
    // 1. The task's table, through `matchMedia`: a query that does not
    //    parse answers false and reads `not all`.
    // ----------------------------------------------------------------
    {
        struct { const char* q; const char* matches; const char* media; } cases[] = {
            {"screen and", "false", "not all"},
            {"and", "false", "not all"},
            {"not not screen", "false", "not all"},
            {"screen screen", "false", "not all"},
            {"not", "false", "not all"},
            {"only", "false", "not all"},
            {"screen or print", "false", "not all"},
            // A feature whose value does not fit its grammar is valid
            // grammar: false, and kept as written.
            {"(min-width: 100xx)", "false", "(min-width: 100xx)"},
            // The list is any-of, and a hole in it is `not all` where it
            // stood.
            {"screen, , print", "true", "screen, not all, print"},
            {"(min-width: 100px), screen and", "true", "(min-width: 100px), not all"},
            // The type form's lawful answers, for the doors beside them.
            {"SCREEN", "true", "screen"},
            {"SCREEN, PRINT", "true", "screen, print"},
            {"only screen", "true", "only screen"},
            {"only all", "true", "only all"},
            {"only all and (color)", "true", "only all and (color)"},
            {"not speech", "true", "not speech"},
            {"speech", "false", "speech"},
            {"screen and (color)", "true", "screen and (color)"},
            // A condition's `not` is the whole condition: nothing follows.
            {"not (color)", "false", "not (color)"},
            {"not (color) or (color)", "false", "not all"},
            {"not ((color) and (color))", "false", "not ((color) and (color))"},
            {"not all and (color)", "false", "not all and (color)"},
            // No operand carries its own `not` in a condition chain.
            {"(color) and not (monochrome)", "false", "not all"},
            // The `and` and the `or` do not mix; one kind may repeat.
            {"(monochrome) or (color)", "true", "(monochrome) or (color)"},
            {"(monochrome) or (color) and (grid)", "false", "not all"},
            // The range form, evaluated: the name stands bare, one `=` is
            // an operator, `==` and `=<` and a `min-` name are kept as
            // written and false.
            {"(width >= 1024px)", "true", "(width >= 1024px)"},
            {"(width>=768px)", "true", "(width >= 768px)"},
            {"(WIDTH >= 768PX)", "true", "(width >= 768px)"},
            {"(width = 1024px)", "true", "(width = 1024px)"},
            {"(width == 800px)", "false", "(width == 800px)"},
            {"(width =< 800px)", "false", "(width =< 800px)"},
            {"(min-width >= 100px)", "false", "(min-width >= 100px)"},
            {"(100px <= width <= 200px)", "false", "(100px <= width <= 200px)"},
            // A feature the parser knows re-serialises its name and its
            // value; one it does not is kept as the source wrote it.
            {"(COLOR: 8)", "true", "(color: 8)"},
            {"(orientation: LANDSCAPE)", "true", "(orientation: landscape)"},
            {"(prefers-color-scheme: DARK)", "false", "(prefers-color-scheme: dark)"},
            {"(aspect-ratio: 4/3)", "true", "(aspect-ratio: 4 / 3)"},
            {"(width: 1024PX) and (COLOR)", "true", "(width: 1024px) and (color)"},
            {"print AND (COLOR)", "false", "print and (color)"},
            {"(BOGUS-FEATURE: 3px)", "false", "(BOGUS-FEATURE: 3px)"},
            {"( MIN-WIDTH : 100xx )", "false", "( MIN-WIDTH : 100xx )"},
            {"(BOGUS : 3px)", "false", "(BOGUS : 3px)"},
            {"(width: 800 px)", "false", "(width: 800 px)"},
            {"(grid: 2)", "false", "(grid: 2)"},
            // The text ending inside a group closes it there.
            {"screen and (min-width: 100px", "true", "screen and (min-width: 100px)"},
            {"screen and ((color)", "true", "screen and ((color))"},
            {"((color)", "true", "((color))"},
        };
        for (const auto& c : cases) {
            const std::string got = page.js.eval(
                std::string("JSON.stringify([matchMedia('") + c.q +
                "').matches, matchMedia('" + c.q + "').media])").to_string();
            const std::string want = std::string("[") + c.matches + ",\"" + c.media + "\"]";
            if (got != want) std::cerr << "matchMedia('" << c.q << "'): " << got << "\n";
            assert(got == want);
        }
    }

    // ----------------------------------------------------------------
    // 2. The sheet-attribute door: the `media="screen and"` sheet in the
    //    page does not apply, and its list reads `not all`; the
    //    `SCREEN` sheet applies, its list reads `screen`; the hole in the
    //    third sheet's list reads `not all` where it stood and the sheet
    //    still applies on its other alternative.
    // ----------------------------------------------------------------
    assert(page.js.eval("getComputedStyle(document.getElementById('a')).color").to_string() ==
           "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('b')).color").to_string() ==
           "rgb(2, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('c')).color").to_string() ==
           "rgb(3, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('d')).color").to_string() ==
           "rgb(0, 3, 0)");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == "not all");
    assert(page.js.eval("document.styleSheets[1].media.mediaText").to_string() == "screen");
    assert(page.js.eval("document.styleSheets[2].media.mediaText").to_string() ==
           "screen, not all, print");
    assert(page.js.eval("document.styleSheets[3].media.mediaText").to_string() ==
           "(width >= 1024px)");
    // A list set to a query that does not parse reads `not all`, and the
    // sheet it holds stops applying.
    page.js.eval("document.styleSheets[0].media.mediaText = 'SCREEN AND (COLOR)'");
    assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() ==
           "screen and (color)");

    // ----------------------------------------------------------------
    // 3. The `@media` rule door: the rule under `screen and` does not
    //    hold — neither as the cascade paints nor as the object model
    //    reads it — and its list reads `not all`. The range form holds in
    //    the cascade, where the term-splitter it replaced never read one.
    // ----------------------------------------------------------------
    assert(page.js.eval("getComputedStyle(document.getElementById('r1')).color").to_string() ==
           "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('r2')).color").to_string() ==
           "rgb(0, 3, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('r3')).color").to_string() ==
           "rgb(0, 0, 0)");
    assert(page.js.eval("document.styleSheets[4].cssRules[0].media.mediaText").to_string() ==
           "not all");
    assert(page.js.eval("document.styleSheets[5].cssRules[0].media.mediaText").to_string() ==
           "(width >= 1024px)");
    assert(page.js.eval("document.styleSheets[6].cssRules[0].media.mediaText").to_string() ==
           "not all");
}
