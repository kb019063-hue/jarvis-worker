// Phase 934: the resolved shorthand retains single-layer longhands after a
// color override. These exact strings are Chromium 158's; jsdom 31's shorter
// shorthand is different, but both agree on the winning color and components.
// The url() reads back as the absolute address it resolves to (Phase 963; the
// page's base is https://example.test/), as Chromium 158 and jsdom 31 report.
TEST(computed_background_color_override_keeps_its_components) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#sheet {background: url(x.png) red; background-color: blue}"
              "#same {background: url(x.png) red; background-color: red}"
              "#priority {background: url(x.png) red !important; background-color: blue}"
              "#position {background: url(x.png) no-repeat 10px 20px / 30px 40px red; background-color: blue}"
              "#current {background: url(x.png) red; background-color: currentcolor; color: green}"
              "#imp {background: url(x.png) red; background-color: blue !important}"
              "#other {background: url(x.png) red; background-color: blue; background-repeat: no-repeat; background-attachment: fixed}"
              "#layer {background: url(x.png),url(y.png) red; background-color: blue}"
              "#gradient {background: linear-gradient(red, blue) yellow; background-color: green}"
              "#inherited {background: url(x.png) red; background-color: inherit}"
              "#reset {background: url(x.png) red; background-color: blue; background-image: none}"
              "#color {background: red; background-color: blue}"
              "</style></head><body>"
              "<div id='sheet'></div><div id='same'></div><div id='priority'></div>"
              "<div id='position'></div><div id='current'></div><div id='reset'></div><div id='color'></div>"
              "<div id='imp'></div><div id='other'></div><div id='layer'></div><div id='gradient'></div>"
              "<div style='background-color: green'><div id='inherited'></div></div>"
              "<div id='inline' style='background: url(x.png) red; background-color: blue'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    const std::string blue = "rgb(0, 0, 255) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box";
    const std::string red = "rgb(255, 0, 0) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box";
    assert(read("sheet", "background") == blue);
    assert(read("inline", "background") == blue);
    assert(read("same", "background") == red);
    assert(read("priority", "background") == red);
    assert(read("imp", "background") == blue);
    assert(read("other", "background") == "rgb(0, 0, 255) url(\"https://example.test/x.png\") no-repeat fixed 0% 0% / auto padding-box border-box");
    assert(read("inherited", "background") == "rgb(0, 128, 0) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box");
    // A layered shorthand is composed of its layers (finding 1059: it used to
    // read back as its stored text with relative urls, where both references
    // give the absolute layered form — Chromium's below, jsdom 31's shorter
    // string of the two urls and the colour). A gradient retains the
    // pre-existing fallback, not a misleading reconstruction.
    assert(read("layer", "background") ==
           "url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box, "
           "rgb(0, 0, 255) url(\"https://example.test/y.png\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("layer", "background-image") == "url(\"https://example.test/x.png\"), url(\"https://example.test/y.png\")");
    assert(read("gradient", "background") == "rgb(0, 128, 0)");
    assert(read("position", "background") == "rgb(0, 0, 255) url(\"https://example.test/x.png\") no-repeat scroll 10px 20px / 30px 40px padding-box border-box");
    assert(read("current", "background") == "rgb(0, 128, 0) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("sheet", "background-image") == "url(\"https://example.test/x.png\")");
    assert(read("sheet", "background-color") == "rgb(0, 0, 255)");
    // Preserve the existing color-only answer; other serializer work is separate.
    assert(read("reset", "background") == "rgb(0, 0, 255)");
    assert(read("color", "background") == "rgb(0, 0, 255)");
    page.js.eval("document.getElementById('inline').style.backgroundColor = 'green'");
    assert(read("inline", "background") == "rgb(0, 128, 0) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box");
}
