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
    // Phase 1000 lifts the two fallbacks this suite pinned. A list of layers is
    // now one entry per layer with the colour on the bottom one, and a
    // gradient's colours are computed colours. Both strings are Chromium 158's.
    assert(read("layer", "background") ==
           "url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box, "
           "rgb(0, 0, 255) url(\"https://example.test/y.png\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("gradient", "background") ==
           "rgb(0, 128, 0) linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) "
           "repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("position", "background") == "rgb(0, 0, 255) url(\"https://example.test/x.png\") no-repeat scroll 10px 20px / 30px 40px padding-box border-box");
    assert(read("current", "background") == "rgb(0, 128, 0) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("sheet", "background-image") == "url(\"https://example.test/x.png\")");
    assert(read("sheet", "background-color") == "rgb(0, 0, 255)");
    // Phase 1000: a `background` that only ever set a colour composes its one
    // layer like any other, so the initial image and repeat are in the string.
    const std::string colour_only =
        "rgb(0, 0, 255) none repeat scroll 0% 0% / auto padding-box border-box";
    assert(read("reset", "background") == colour_only);
    assert(read("color", "background") == colour_only);
    page.js.eval("document.getElementById('inline').style.backgroundColor = 'green'");
    assert(read("inline", "background") == "rgb(0, 128, 0) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box");
}
