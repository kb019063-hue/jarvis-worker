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
        "(color) or (hover)",
        "screen and (min-width: 100xx)",
        "not screen and (min-width: 100xx)",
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
    assert(page.js.eval("matchMedia('screen, print').matches").to_string() == "true");
    assert(page.js.eval("matchMedia('not screen').matches").to_string() == "false");

    // The same parse result gates @media and a stylesheet's media attribute.
    page.load("<!doctype html><style media='screen and'>#bad{color:red}</style>"
              "<style>@media screen or print { #also-bad { color: red } }</style>"
              "<div id='bad'>bad</div><div id='also-bad'>also bad</div>");
    assert(page.js.eval("getComputedStyle(document.getElementById('bad')).color").to_string() == "rgb(0, 0, 0)");
    assert(page.js.eval("getComputedStyle(document.getElementById('also-bad')).color").to_string() == "rgb(0, 0, 0)");
}
