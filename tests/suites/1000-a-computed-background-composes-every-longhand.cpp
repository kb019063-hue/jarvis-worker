// Phase 1000: a computed `background` composes all of its longhands, not one
// layer of them. Every string here is Chromium 158's, as measured by
// tools/computed/background_override_probe.py; jsdom 31's shorter answer is
// recorded in docs/phases/934-...md and is not the shape this reads back.
TEST(a_computed_background_composes_all_of_its_longhands) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              // One layer, every component written, then a later colour.
              "#full {background: url(x.png) no-repeat 10px 20px / 30px 40px red; background-color: blue}"
              // A gradient: the colours compute, the stops keep their positions.
              "#gradient {background: linear-gradient(red, blue) yellow; background-color: green}"
              "#stops {background-image: linear-gradient(to right, red 10px, blue 90%)}"
              // Two layers, the colour on the bottom one.
              "#layers {background: url(x.png), url(y.png) red; background-color: blue}"
              "#five {background: url(a.png), url(b.png), url(c.png), url(d.png), url(e.png) red}"
              // A colour written alone, and a later image reset.
              "#color {background: red; background-color: blue}"
              "#reset {background: url(x.png) red; background-color: blue; background-image: none}"
              // Keyword positions compute to percentages.
              "#keywords {background: no-repeat center url(x.png) red; background-color: blue}"
              "#edges {background: url(x.png) right 10px; background-color: green}"
              "#bottom {background: url(x.png) no-repeat bottom}"
              // A longhand written one at a time still composes.
              "#manual {background-image: url(x.png); background-repeat: no-repeat; background-color: blue}"
              "</style></head><body>"
              "<div id='full'></div><div id='gradient'></div><div id='stops'></div>"
              "<div id='layers'></div><div id='five'></div><div id='color'></div>"
              "<div id='reset'></div><div id='keywords'></div><div id='edges'></div>"
              "<div id='bottom'></div>"
              "<div id='manual'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    const std::string layer = "repeat scroll 0% 0% / auto padding-box border-box";

    assert(read("full", "background") ==
           "rgb(0, 0, 255) url(\"https://example.test/x.png\") no-repeat scroll 10px 20px / 30px 40px padding-box border-box");
    // Chromium's order is colour, image, repeat, attachment, position / size,
    // origin, clip -- one entry per layer, the layers joined by ", ".
    assert(read("gradient", "background") ==
           "rgb(0, 128, 0) linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) " + layer);
    // A stop's position is not a colour and keeps its text.
    assert(read("stops", "background-image") ==
           "linear-gradient(to right, rgb(255, 0, 0) 10px, rgb(0, 0, 255) 90%)");
    assert(read("layers", "background") ==
           "url(\"https://example.test/x.png\") " + layer + ", rgb(0, 0, 255) url(\"https://example.test/y.png\") " + layer);
    assert(read("layers", "background-image") == "url(\"https://example.test/x.png\"), url(\"https://example.test/y.png\")");
    assert(read("layers", "background-position") == "0% 0%, 0% 0%");
    assert(read("layers", "background-repeat") == "repeat, repeat");
    assert(read("layers", "background-color") == "rgb(0, 0, 255)");
    // Five layers keep five entries; the colour is written once, on the last.
    assert(read("five", "background-image") ==
           "url(\"https://example.test/a.png\"), url(\"https://example.test/b.png\"), url(\"https://example.test/c.png\"), url(\"https://example.test/d.png\"), url(\"https://example.test/e.png\")");
    const std::string five = read("five", "background");
    assert(five.find("rgb(255, 0, 0)") == five.rfind("rgb(255, 0, 0)"));
    assert(five.find("rgb(255, 0, 0) url(\"https://example.test/e.png\")") != std::string::npos);
    // A background that only ever named a colour composes its one layer too.
    const std::string colour_only = "rgb(0, 0, 255) none " + layer;
    assert(read("color", "background") == colour_only);
    assert(read("reset", "background") == colour_only);
    // A keyword position computes to the percentage it stands for (§2.4).
    assert(read("keywords", "background") ==
           "rgb(0, 0, 255) url(\"https://example.test/x.png\") no-repeat scroll 50% 50% / auto padding-box border-box");
    assert(read("keywords", "background-position") == "50% 50%");
    // `right 10px` is the horizontal end and 10px down (`100% 10px`); a lone
    // `bottom` names the vertical axis alone and centres the other.
    assert(read("edges", "background-position") == "100% 10px");
    assert(read("bottom", "background-position") == "50% 100%");
    // Longhands written one at a time compose the same way a shorthand does.
    assert(read("manual", "background") ==
           "rgb(0, 0, 255) url(\"https://example.test/x.png\") no-repeat scroll 0% 0% / auto padding-box border-box");
    // And a later winning longhand is in the string without any re-parse.
    page.js.eval("document.getElementById('full').style.backgroundColor = 'green'");
    assert(read("full", "background") ==
           "rgb(0, 128, 0) url(\"https://example.test/x.png\") no-repeat scroll 10px 20px / 30px 40px padding-box border-box");
}
