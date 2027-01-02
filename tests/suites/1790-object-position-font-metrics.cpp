// Phase 1790, finding 1790: computed `object-position` resolves font-relative
// units from the element's own metrics. The declaration keeps those units;
// the computed value turns them into px. The oracle is Chromium 158.0.0 at
// 800x600, read with `tools/watch/chrome.sh` before this suite was written.
TEST(object_position_resolves_font_metric_units) {
    using namespace litebird;

    const auto check = [](TestPage& page, const std::string& value,
                          const std::string& declared, const std::string& computed) {
        page.js.eval("probe(" + value + ")");
        const std::string got = page.js.eval("probeResult").to_string();
        const std::string want = declared + " " + computed;
        if (got != want) {
            std::fprintf(stderr, "object-position %s: got %s, want %s\n",
                         value.c_str(), got.c_str(), want.c_str());
        }
        assert(got == want);
    };
    const auto load = [](TestPage& page, const char* style) {
        page.document().set_viewport_size(800.0f, 600.0f);
        page.js.load_page(std::string("<!doctype html><html><head><style>") + style +
                          "</style></head><body><div id=\"x\"></div></body></html>");
        page.js.notify_document_loaded();
        page.js.eval(
            "var x = document.getElementById('x');"
            "function probe(value) {"
            "  x.style.objectPosition = value;"
            "  probeResult = JSON.stringify(x.style.getPropertyValue('object-position')) + ' ' +"
            "                 JSON.stringify(getComputedStyle(x).objectPosition);"
            "}");
    };

    // No author font declaration: Chromium's UA default face gives 10.1797px
    // for ch, 8.75px for ex, and 19px for the normal line height.
    TestPage plain;
    load(plain, "");
    check(plain, "'1ch 0'", "\"1ch 0px\"", "\"10.1797px 0px\"");
    check(plain, "'1ex 0'", "\"1ex 0px\"", "\"8.75px 0px\"");
    check(plain, "'1lh 0'", "\"1lh 0px\"", "\"19px 0px\"");
    check(plain, "'1ch 1ex'", "\"1ch 1ex\"", "\"10.1797px 8.75px\"");
    check(plain, "'calc(1ch + 5px) 0'", "\"calc(1ch + 5px) 0px\"", "\"15.1797px 0px\"");
    check(plain, "'calc(1ex + 5px) 0'", "\"calc(1ex + 5px) 0px\"", "\"13.75px 0px\"");
    check(plain, "'calc(1lh + 5px) 0'", "\"calc(1lh + 5px) 0px\"", "\"24px 0px\"");
    check(plain, "'min(1ch, 20px) 0'", "\"min(1ch, 20px) 0px\"", "\"10.1797px 0px\"");
    check(plain, "'right 1ch bottom 0'", "\"right 1ch bottom 0px\"", "\"calc(100% - 10.1797px) 100%\"");
    check(plain, "'calc(1ch + 1ex) 0'", "\"calc(1ch + 1ex) 0px\"", "\"18.9297px 0px\"");
    check(plain, "'calc(1lh + 1ch) 0'", "\"calc(1ch + 1lh) 0px\"", "\"29.1797px 0px\"");

    // An author font on the body is inherited by the probe. Its explicit
    // serif face and 20px line height give different ex and lh answers.
    TestPage styled;
    load(styled, "body{margin:0;font:16px/20px serif}");
    check(styled, "'1ch 0'", "\"1ch 0px\"", "\"10.1797px 0px\"");
    check(styled, "'1ex 0'", "\"1ex 0px\"", "\"9px 0px\"");
    check(styled, "'1lh 0'", "\"1lh 0px\"", "\"20px 0px\"");
    check(styled, "'1ch 1ex'", "\"1ch 1ex\"", "\"10.1797px 9px\"");
    check(styled, "'calc(1ex + 5px) 0'", "\"calc(1ex + 5px) 0px\"", "\"14px 0px\"");
    check(styled, "'calc(1lh + 5px) 0'", "\"calc(1lh + 5px) 0px\"", "\"25px 0px\"");
    check(styled, "'calc(1ch + 1ex) 0'", "\"calc(1ch + 1ex) 0px\"", "\"19.1797px 0px\"");
    check(styled, "'calc(1lh + 1ch) 0'", "\"calc(1ch + 1lh) 0px\"", "\"30.1797px 0px\"");
}
