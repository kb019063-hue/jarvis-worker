// Phase 924, finding 924: malformed media-query grammar must not match, including under negation.
TEST(malformed_media_queries_are_not_negatable) {
    assert(CssParser::parse_media_query_list("screen and").matches(1024.0f, 768.0f) == false);
    TestPage page;
    const std::vector<std::string> malformed = {
        "screen and",
        "and",
        "not",
        "not and",
        "only",
        "not not screen",
        "not only screen",
        "screen screen",
        "screen or print",
        "screen (color)",
        "only (color)",
        "screen and (color) and",
        "screen and (color) or (hover)",
        "(color) and (hover) or (pointer)",
        "screen and (min-width: 100xx)",
        "not screen and (min-width: 100xx)",
        "screen and (width ~ 100px)",
        "not screen and (width ~ 100px)",
        "(foo)",
        "(foo: bar)",
        "screen and (foo)",
        "(min-width: 100px) and (foo)",
        "(min-width)",
        "(color: red)",
        "(hover: maybe)",
        "(prefers-color-scheme: purple)",
        "(100px < width > 50px)",
        "(height > 100px) and not (width < 100px)",
        "(height > 100px) or not (width < 100px)",
        "(monochrome)",
        "(grid)",
        "(scan: progressive)",
        "(max-aspect-ratio: 1/1)",
    };
    for (const auto& query : malformed) {
        const std::string expression = "matchMedia('" + query + "').matches";
        assert(page.js.eval(expression).to_string() == "false");
    }

    // Unknown media types are valid-but-false and can still be negated;
    // valid `only`, feature conjunctions and comma alternatives are preserved.
    assert(CssParser::parse_media_query_list("not bogus").matches(1024.0f, 768.0f));
    assert(CssParser::parse_media_query_list("only screen").matches(1024.0f, 768.0f));
    assert(page.js.eval("matchMedia('not bogus').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('only screen').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('only screen and (min-width: 500px)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('screen and (min-width: 500px) and (orientation: landscape)').matches")
               .to_string() == "true");
    assert(page.js.eval("matchMedia('(color) or (hover)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('screen and ((color) or (hover))').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(resolution >= 1dppx)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(aspect-ratio > 1/1)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(device-width >= 100px)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(min-width: calc(50px + 50px))').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(min-width: -1px)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(max-width: -1px)').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('(foo) or (min-width: 100px)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('(min-width: 100px) or (foo)').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('screen and (min-width: 100px').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('((color)').matches").to_string() == "true");

    // These browser-aligned cases regressed in the returned PR. They exercise
    // exact/range sizes at the page viewport, math/relative lengths, nested
    // `not`, and media features the default screen can answer.
    const std::vector<std::string> browser_true = {
        "(width: 800px)", "(height: 600px)", "(width: calc(800px))",
        "(width <= 900px)", "(width<=900px)", "(900px >= width)",
        "(width = 800px)", "(800px = width)", "(100px <= width <= 900px)",
        "(100px < width < 900px)", "(100px < width <= 900px)",
        "(min-width: calc(100px))", "(min-width: max(100px, 200px))",
        "(min-width: 10vw)", "(min-width: 1ex)", "(min-width: 1ch)",
        "screen and (not (monochrome))", "not (not (color))",
        "(color) and (not (grid))", "screen and (color) and (not (grid))",
        "(min-color: 1)", "(resolution: 1dppx)", "(min-resolution: 1dppx)",
        "(resolution: 96dpi)", "(min-resolution: 1x)", "(grid: 0)",
        "(update: fast)", "(overflow-block: scroll)", "(overflow-inline: scroll)",
        "(prefers-contrast: no-preference)", "(forced-colors: none)",
        "(display-mode: browser)", "(min-device-width: 100px)",
        "(device-height: 600px)", "(device-aspect-ratio: 4/3)",
        "(scripting: enabled)", "(dynamic-range: standard)", "(color-gamut: srgb)",
        "(min-width: 100px) and (color) and (grid: 0)", "(color) or func(x)",
        "(not (min-width: 9999px))",
        // Independent checks from the 1,175-query browser matrix: nested
        // groups, unknown-value propagation through `not`/`or`, and media
        // features whose DOM and layout evaluators must agree.
        "screen and ((color))", "( (color) )", "not print and (unknown)",
        "(aspect-ratio > 1)", "(-webkit-device-pixel-ratio: 1)",
        "(-webkit-min-device-pixel-ratio: 1)", "(min-color-index: 0)",
        "(monochrome: 0)", "(prefers-color-scheme)",
        "(not (width: red)) or (color)", "(color)and (hover)",
        "all and ((height > 100px) and (width > 100px))",
        "screen and ((height > 100px) and (width > 100px))",
        "only screen and ((height > 100px) and (width > 100px))",
        "not print and ((height > 100px) and (width > 100px))",
        "not print and ((height > 100px) and (unknown))",
        "(width >= calc(50em - 1px))", "(color >= 8)", "(color > 0)",
        "(color-index >= 0)", "(monochrome >= 0)", "(max-monochrome: 0)",
        "(min-monochrome: 0)", "(color-gamut)", "(overflow-inline)",
        "(overflow-block)", "(scripting)", "(update)", "(display-mode)",
        "(-webkit-device-pixel-ratio)", "((pointer: none))", "((any-pointer: none))",
        "(not func(x)) or (height > 100px)", "(height > 100px)and (width > 100px)"
    };
    for (const auto& query : browser_true) {
        assert(page.js.eval("matchMedia('" + query + "').matches").to_string() == "true");
        assert(CssParser::parse_media_query_list(query).matches(800.0f, 600.0f));
    }
    assert(page.js.eval("matchMedia('not (inverted-colors: none)').matches").to_string() == "false");
    assert(!CssParser::parse_media_query_list("not (inverted-colors: none)").matches(800.0f, 600.0f));
    assert(page.js.eval("matchMedia('not (inverted-colors)').matches").to_string() == "false");
    assert(!CssParser::parse_media_query_list("not (inverted-colors)").matches(800.0f, 600.0f));
    assert(page.js.eval("matchMedia('not (bogus), print').matches").to_string() == "false");
    assert(page.js.eval("matchMedia('not (bogus)').matches").to_string() == "false");
    TestPage resized_page;
    resized_page.document().set_viewport_size(400.0f, 300.0f);
    assert(resized_page.js.eval("matchMedia('(max-width: 50vw)').matches").to_string() == "false");
    assert(resized_page.js.eval("matchMedia('(min-width: 10vw)').matches").to_string() == "true");

    // The malformed @media cases the lander called out stay false when read by
    // getComputedStyle, even though valid adjacent conditions still apply.
    const std::vector<std::string> browser_false_rules = {
        "(foo)", "(foo: bar)", "screen and (foo)",
        "(min-width: 100px) and (foo)", "(min-width)", "(color: red)",
        "(hover: maybe)", "(prefers-color-scheme: purple)",
        "(100px < width > 50px)", "(monochrome)",
        "(grid)", "(scan: progressive)",
        "(max-aspect-ratio: 1/1)"
    };
    std::string media_html = "<!doctype html><style>";
    for (std::size_t i = 0; i < browser_false_rules.size(); ++i) {
        media_html += "@media " + browser_false_rules[i] + " { #false" + std::to_string(i) +
                      " { color: red } }";
    }
    media_html += "</style><style media='(width <= 900px)'>#attr-match{color:green}</style>";
    media_html += "<style>@media (width <= 900px) { #rule-match{color:green} }</style>";
    for (std::size_t i = 0; i < browser_false_rules.size(); ++i) {
        media_html += "<div id='false" + std::to_string(i) + "'>x</div>";
    }
    media_html += "<div id='attr-match'>a</div><div id='rule-match'>r</div>";
    TestPage style_page;
    style_page.load(media_html);
    for (std::size_t i = 0; i < browser_false_rules.size(); ++i) {
        const std::string id = "false" + std::to_string(i);
        assert(style_page.js.eval("getComputedStyle(document.getElementById('" + id + "')).color")
                   .to_string() == "rgb(0, 0, 0)");
    }
    assert(style_page.js.eval("getComputedStyle(document.getElementById('attr-match')).color")
               .to_string() == "rgb(0, 128, 0)");
    assert(style_page.js.eval("getComputedStyle(document.getElementById('rule-match')).color")
               .to_string() == "rgb(0, 128, 0)");

    const std::vector<std::string> evaluator_consistency = {
        "screen and ((color))", "( (color) )", "not print and (unknown)",
        "(aspect-ratio > 1)", "(-webkit-device-pixel-ratio: 1)",
        "(-webkit-min-device-pixel-ratio: 1)", "(min-color-index: 0)",
        "(monochrome: 0)", "(prefers-color-scheme)",
        "(not (width: red)) or (color)",
        "all and ((height > 100px) and (width > 100px))",
        "(width >= calc(50em - 1px))", "(color >= 8)", "(color-index >= 0)",
        "(monochrome >= 0)", "(max-monochrome: 0)", "(min-monochrome: 0)",
        "(color-gamut)", "(overflow-inline)", "(overflow-block)", "(scripting)",
        "(update)", "(display-mode)", "(-webkit-device-pixel-ratio)",
        "((pointer: none))", "((any-pointer: none))",
        "(not func(x)) or (height > 100px)", "(height > 100px)and (width > 100px)"
    };
    std::string consistency_html = "<!doctype html>";
    for (std::size_t i = 0; i < evaluator_consistency.size(); ++i) {
        const std::string id = std::to_string(i);
        const std::string& query = evaluator_consistency[i];
        consistency_html += "<style media='" + query + "'>#attr" + id + "{color:green;margin-left:7px}</style>";
        consistency_html += "<style>@media " + query + "{#rule" + id + "{color:green;margin-left:7px}}</style>";
        consistency_html += "<div id='attr" + id + "'>a</div><div id='rule" + id + "'>r</div>";
    }
    TestPage consistency_page;
    consistency_page.load(consistency_html);
    for (std::size_t i = 0; i < evaluator_consistency.size(); ++i) {
        for (const std::string prefix : {"attr", "rule"}) {
            const std::string id = prefix + std::to_string(i);
            assert(consistency_page.js.eval("getComputedStyle(document.getElementById('" + id + "')).color")
                       .to_string() == "rgb(0, 128, 0)");
        }
    }

    assert(page.js.eval("matchMedia('screen and ((min-width: 1200px) or (max-width: 500px))').matches")
               .to_string() == "false");
    assert(page.js.eval("matchMedia('screen, print').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('not screen').matches").to_string() == "false");

    // The same parse result gates @media and a stylesheet's media attribute.
    page.load("<!doctype html><style media='screen and'>#bad{color:red}</style>"
              "<style>@media screen or print { #also-bad { color: red } }</style>"
              "<style media='(foo)'>#unknown-media{color:red}</style>"
              "<style>@media (foo) { #unknown-rule { color: red } }</style>"
              "<style media='screen and (min-width: 100px'>#recovered-attr{color:green}</style>"
              "<style>@media screen and (min-width: 100px { #unclosed-rule { color: green } }</style>"
              "<div id='bad'>bad</div><div id='also-bad'>also bad</div>"
              "<div id='unknown-media'>unknown media</div><div id='unknown-rule'>unknown rule</div>"
              "<div id='recovered-attr'>attribute</div><div id='unclosed-rule'>rule</div>");
    assert(page.js.eval("getComputedStyle(document.getElementById('bad')).color").to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('also-bad')).color").to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('unknown-media')).color").to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('unknown-rule')).color").to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('recovered-attr')).color").to_string() == "rgb(0, 128, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('unclosed-rule')).color").to_string() == "rgb(0, 0, 0)");
}
