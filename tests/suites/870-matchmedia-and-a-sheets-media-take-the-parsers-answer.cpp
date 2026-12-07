// Phase 870: `window.matchMedia` and a sheet's `media` list take the parser's
// answer. One evaluator has served every reader since Phase 857, but it was a
// string search: it read `not` as nothing (so `not all` matched), took a media
// type or feature it did not know as matching (so `bogus` matched), and asked
// each comma alternative as its own whole list. The parser that reads `@media`
// rules was already right on all of this (Media Queries 4 §2.1, §3), so the
// evaluator now parses and asks it. Measured against jsdom 31.0.0 and
// Chromium 158.0.0 (jsdom has no `window.matchMedia`; the sheet pins are its):
//
//   `not` negates the rest of its query: `not all` is false, `not print` true;
//   an unknown type is false, and negation negates a false: `bogus` false,
//     `not bogus` true;
//   an unknown or malformed feature makes the whole query false even under
//     `not`: `screen and (bogus-feature)`, `not screen and (bogus)`,
//     `(min-width: bogus)` all false;
//   `only` is dropped: `only screen` matches like `screen`;
//   one prefix: `not only screen` is not a query and is false;
//   a comma list matches when ANY alternative matches: `screen, print` and
//     `not print, screen` true here;
//   the sheet's `media` attribute follows the same evaluator: `not all`,
//     `not screen`, `bogus`, `screen and (bogus-feature)` leave the rule
//     unread; `not print` lets it through.
TEST(matchmedia_and_a_sheets_media_take_the_parsers_answer) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>"
              "<style id='s' media='screen'>#e { color: rgb(13, 14, 15); }</style>"
              "</head><body><div id='e'>e</div></body></html>");
    const char* color_e = "getComputedStyle(document.getElementById('e')).color";

    // matchMedia: `not` negates, an unknown type is false, negation of a false
    // is true, `only` is dropped, and any alternative matching is enough.
    assert(page.js.eval("matchMedia('not all').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not screen').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not print').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('bogus').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not bogus').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('tty').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not tty').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('only screen').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('only print').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not only screen').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('screen, print').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('not print, screen').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('print, not screen').matches").to_string() == "false");

    // Features: a bound one answers, an unknown or malformed one makes the
    // whole query false even under `not`.
    assert(page.js.eval("matchMedia('screen and (min-width: 500px) and "
                        "(orientation: landscape)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('screen and (color)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('all and (monochrome)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('screen and (bogus-feature)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not all and (bogus-feature)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not screen and (bogus)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('(min-width: bogus)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('(orientation: sideways)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('screen and (min-width: 500px) and (bogus)').matches")
               .to_string() == "false");
    // The window: 1024x768 on this engine as on jsdom.
    assert(page.js.eval("matchMedia('(max-width: 800px)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('(min-width: 801px)').matches").to_string() == "true");

    // The sheet's `media` attribute: the same evaluator at the cascade, and the
    // serialised text back through the list (Phase 864's sync, unchanged).
    assert(page.js.eval(color_e).to_string() == "rgb(13, 14, 15)");
    const char* rows[][2] = {
        {"not all", "rgb(0, 0, 0)"},
        {"not screen", "rgb(0, 0, 0)"},
        {"bogus", "rgb(0, 0, 0)"},
        {"screen and (bogus-feature)", "rgb(0, 0, 0)"},
        {"all and (max-width: 10px)", "rgb(0, 0, 0)"},
        {"(max-width: 10px)", "rgb(0, 0, 0)"},
        {"not print", "rgb(13, 14, 15)"},
        {"not all and (max-width: 10px)", "rgb(13, 14, 15)"},
        {"only screen", "rgb(13, 14, 15)"},
        {"screen, print", "rgb(13, 14, 15)"},
        {"not print, screen", "rgb(13, 14, 15)"},
    };
    for (const auto& row : rows) {
        page.js.eval(std::string("document.getElementById('s').setAttribute('media', '")
                         + row[0] + "');");
        assert(page.js.eval(color_e).to_string() == row[1]);
        assert(page.js.eval("document.styleSheets[0].media.mediaText").to_string() == row[0]);
    }
}
