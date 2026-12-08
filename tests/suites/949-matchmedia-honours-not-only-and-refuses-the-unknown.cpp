// Phase 949, finding 949: `matchMedia` and a stylesheet's `media` attribute
// take Media Queries 4 §3's answers — `not` negates, `only` is a modifier,
// the comma list is any-of, an unknown media type is valid and matches
// nothing (so `not bogus` matches), an unknown feature or a value that does
// not fit its grammar is the third answer that cannot match, a query that
// does not parse is `not all` even under `not`, and the level-4 grammar's
// `or`, nesting, range and `calc()` forms parse. Before this phase the one
// evaluator read `not` as nothing and took any type or feature it did not
// know as matching, so `matchMedia("not all")` was true, `matchMedia("bogus")`
// with it, and a sheet under `media="not all"` applied.
//
// The measured answers this suite pins are the task's two tables (the row's,
// re-measured against the standard) and the landing session's list of the
// queries Chromium answers true — resolution, a ratio, the device width, a
// feature in the boolean context, the usual-value features, and the grammar
// of level 4 — which the reverted Phase 870 had answered false by handing
// the query to a parser that knows fewer features than a browser. The window
// the evaluator asks is 1024x768, the row's own gap
// (915-matchmedia-asks-a-window-1024-wide-where-the-page-is-800): a query
// whose answer turns on the page's width is pinned to what that window
// answers, with a comment where Chromium's 800-wide watch window differs.
TEST(matchmedia_honours_not_only_and_refuses_the_unknown) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>"
              "<style>#p { color: rgb(0, 0, 255); }</style>"
              "<style media='not all'>#p { color: rgb(1, 1, 1); }</style>"
              "<style media='not screen'>#p { color: rgb(2, 2, 2); }</style>"
              "<style media='not print'>#p { color: rgb(3, 3, 3); }</style>"
              "<style media='bogus'>#p { color: rgb(4, 4, 4); }</style>"
              "<style media='screen and (bogus-feature)'>#p { color: rgb(5, 5, 5); }</style>"
              "<style media='all and (max-width: 10px)'>#p { color: rgb(6, 6, 6); }</style>"
              "<style media='not all and (max-width: 10px)'>#p { color: rgb(7, 7, 7); }</style>"
              "<style media='only screen'>#p { color: rgb(8, 8, 8); }</style>"
              "</head><body><p id='p'>probe</p></body></html>");

    // ----------------------------------------------------------------
    // 1. The row's first table: `not` and `only`, the unknown type, the
    //    unknown feature. Each `matchMedia(q).matches` against the answer
    //    the standard gives.
    // ----------------------------------------------------------------
    {
        struct { const char* q; const char* want; } cases[] = {
            // The row's own line: the old evaluator read `not` as nothing
            // and the unknown as matching, so `not all` was true.
            {"not all", "false"},
            {"not screen", "false"},
            {"not print", "true"},
            {"bogus", "false"},
            {"screen and (bogus-feature)", "false"},
            {"only screen", "true"},
            {"all and (max-width: 10px)", "false"},
            {"not all and (max-width: 10px)", "true"},
            // The modifier of a valid unknown type: `not bogus` matches.
            {"not bogus", "true"},
            {"only bogus", "false"},
            // The malformed queries of the parsing row, which must stay
            // false under `not` too: a query that does not parse is
            // `not all` whatever stands before it.
            {"screen and", "false"},
            {"and", "false"},
            {"not", "false"},
            {"only", "false"},
            {"not not screen", "false"},
            {"not only screen", "false"},
            {"screen screen", "false"},
            {"screen or print", "false"},
            {"screen (color)", "false"},
            {"only (color)", "false"},
            {"screen and (color) and", "false"},
            {"not(min-width: 100px)", "false"},
            // The list is any-of, and the empty query matches everything.
            {"screen, print", "true"},
            {"print, not print", "true"},
            {"screen, ", "true"},
            {"", "true"},
            {"   ", "true"},
        };
        for (const auto& c : cases) {
            const std::string got = page.js.eval(
                std::string("matchMedia('") + c.q + "').matches").to_string();
            if (got != c.want) std::cerr << "matchMedia('" << c.q << "'): " << got << "\n";
            assert(got == c.want);
        }
    }

    // ----------------------------------------------------------------
    // 2. The landing session's list of the trues to keep: features a
    //    browser answers and a parser that knows fewer would answer
    //    false. Resolution, a ratio, the device, the boolean context, the
    //    usual values, and the level-4 grammar.
    // ----------------------------------------------------------------
    {
        const char* trues[] = {
            "(resolution: 1dppx)",
            "(resolution: 96dpi)",
            "(min-resolution: 1dppx)",
            "(max-resolution: 1dppx)",
            "(-webkit-min-device-pixel-ratio: 1)",
            "(-webkit-device-pixel-ratio: 1)",
            "(-webkit-max-device-pixel-ratio: 1)",
            "(aspect-ratio: 4/3)",
            "(min-aspect-ratio: 1/1)",
            "(min-device-aspect-ratio: 1/1)",
            "(device-width)",
            "(max-device-width: 5000px)",
            "(width)",
            "(height)",
            "(display-mode: browser)",
            "(scripting: enabled)",
            "(update: fast)",
            "(overflow-block: scroll)",
            "(color-gamut: srgb)",
            "(dynamic-range: standard)",
            "(forced-colors: none)",
            "(prefers-contrast: no-preference)",
            "(grid: 0)",
            "(monochrome: 0)",
            "(min-color: 8)",
            "(pointer: none)",
            // The grammar of level 4: `or`, the nested group, `not` over
            // a group, and a `calc()` in a value.
            "(min-width: 100px) or (min-width: 5000px)",
            "((min-width: 100px))",
            "(min-width: 100px) and (not (min-width: 5000px))",
            "not (not (min-width: 100px))",
            "(min-width: 100px) or (unknown-feature: 1)",
            "screen and (min-width: calc(50px + 50px))",
        };
        for (const char* q : trues) {
            const std::string got = page.js.eval(
                std::string("matchMedia('") + q + "').matches").to_string();
            if (got != "true") std::cerr << "matchMedia('" << q << "'): " << got << "\n";
            assert(got == "true");
        }
        // And the false side of the same families: the value the window
        // does not answer, the feature that is not there.
        struct { const char* q; const char* want; } falses[] = {
            {"(-webkit-min-device-pixel-ratio: 2)", "false"},
            {"(aspect-ratio: 16/9)", "false"},
            {"(max-device-width: 500px)", "false"},
            {"(resolution: 2dppx)", "false"},
            {"(pointer: fine)", "false"},
            {"(pointer: coarse)", "false"},
            {"(prefers-color-scheme: dark)", "false"},
            {"(prefers-reduced-motion: reduce)", "false"},
            {"(hover: none)", "false"},
            {"(orientation: portrait)", "false"},
            {"(min-width: bogus)", "false"},
            {"(min-width:)", "false"},
            {"(color-gamut: p3)", "false"},
            {"(scripting: none)", "false"},
            {"(display-mode: fullscreen)", "false"},
            // The range form parses; at this evaluator's 1024-wide window
            // the interval misses, where Chromium's 800-wide watch window
            // sat inside it — row 915's own gap, not this row's.
            {"(400px <= width <= 800px)", "false"},
            {"(400px <= width <= 5000px)", "true"},
            {"(width >= 400px)", "true"},
            {"(width > 5000px)", "false"},
        };
        for (const auto& c : falses) {
            const std::string got = page.js.eval(
                std::string("matchMedia('") + c.q + "').matches").to_string();
            if (got != c.want) std::cerr << "matchMedia('" << c.q << "'): " << got << "\n";
            assert(got == c.want);
        }
    }

    // ----------------------------------------------------------------
    // 2b. A query whose text ends inside a parenthesis is the query that
    //     results when what is open is closed where the text ends — a CSS
    //     token stream closes its constructs at the end of input — not a
    //     malformed one. The landing watch's matrix named the first two,
    //     8 December 2026: Chromium 158 matches both, and the phase's
    //     first cut called them malformed.
    // ----------------------------------------------------------------
    {
        assert(page.js.eval("matchMedia('screen and (min-width: 100px').matches").to_string() == "true");
        assert(page.js.eval("matchMedia('((color)').matches").to_string() == "true");
        assert(page.js.eval("matchMedia('(min-width: 100px').matches").to_string() == "true");
        // The negation of the query the EOF-closed group makes does not
        // match, and a value that does not fit inside the unclosed group
        // is still no match.
        assert(page.js.eval("matchMedia('not (min-width: 100px').matches").to_string() == "false");
        assert(page.js.eval("matchMedia('screen and (min-width: 100px x').matches").to_string() == "false");
        // Nothing was opened where the text ends: still no parse.
        assert(page.js.eval("matchMedia('screen and').matches").to_string() == "false");
    }

    // ----------------------------------------------------------------
    // 3. The row's second table, one sheet under each `media` attribute as
    //    `getComputedStyle` reads it. `not print`, `not all and
    //    (max-width: 10px)` and `only screen` apply — the last one wins —
    //    and `not all`, `not screen`, `bogus`, `screen and
    //    (bogus-feature)` and `all and (max-width: 10px)` do not. Each
    //    sheet answers through the same evaluator `matchMedia` asks.
    // ----------------------------------------------------------------
    // The page as written: the last applying sheet is `only screen`.
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color")
               .to_string() == "rgb(8, 8, 8)");
    // Every sheet under `not all` applies nowhere: the baseline stands.
    page.js.eval("for (var i = 1; i < document.styleSheets.length; ++i) document.styleSheets[i].media.mediaText = 'not all'");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color")
               .to_string() == "rgb(0, 0, 255)");
    // `not print` alone: the third sheet's colour.
    page.js.eval("document.styleSheets[3].media.mediaText = 'not print'");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color")
               .to_string() == "rgb(3, 3, 3)");
    // Back under `not all`: the sheet leaves the cascade (Phase 857's write
    // path — the mediaText write re-evaluates the sheet).
    page.js.eval("document.styleSheets[3].media.mediaText = 'not all'");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color")
               .to_string() == "rgb(0, 0, 255)");
    // A sheet under an unknown type: valid, and it matches nothing.
    page.js.eval("document.styleSheets[1].media.mediaText = 'bogus'");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color")
               .to_string() == "rgb(0, 0, 255)");
    // The empty list matches everything: the sheet applies again.
    page.js.eval("document.styleSheets[1].media.mediaText = ''");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).color")
               .to_string() == "rgb(1, 1, 1)");

    // ----------------------------------------------------------------
    // 3b. The same two queries of the landing watch's matrix as a sheet's
    //     `media` attribute: the sheet applies, where the first cut left
    //     it out of the cascade.
    // ----------------------------------------------------------------
    {
        TestPage eof_page;
        eof_page.load("<!doctype html><html><head>"
                      "<style>#p { color: rgb(0, 0, 255); }</style>"
                      "<style media='screen and (min-width: 100px'>"
                      "#p { color: rgb(1, 1, 1); }</style>"
                      "</head><body><p id='p'>probe</p></body></html>");
        assert(eof_page.js.eval("getComputedStyle(document.getElementById('p')).color")
                   .to_string() == "rgb(1, 1, 1)");
    }
    {
        TestPage eof_page;
        eof_page.load("<!doctype html><html><head>"
                      "<style>#p { color: rgb(0, 0, 255); }</style>"
                      "<style media='((color)'>#p { color: rgb(2, 2, 2); }</style>"
                      "</head><body><p id='p'>probe</p></body></html>");
        assert(eof_page.js.eval("getComputedStyle(document.getElementById('p')).color")
                   .to_string() == "rgb(2, 2, 2)");
    }
}
