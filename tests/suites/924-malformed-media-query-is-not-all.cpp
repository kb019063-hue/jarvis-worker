// Phase 924, finding 924: malformed media-query grammar must not match, including under negation.
TEST(malformed_media_queries_are_not_negatable) {
    assert(CssParser::parse_media_query_list("screen and").matches(1024.0f, 768.0f) == false);
    TestPage page;
    const std::vector<std::string> malformed = {
        "screen and",
        "and",
        "not",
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
        "(color)and (hover)",
        "(monochrome)",
        "(grid)",
        "(scan: progressive)",
        "(inverted-colors: none)",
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
