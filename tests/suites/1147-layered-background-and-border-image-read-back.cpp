// Phase 1147, from the reads Phase 963 left open: a multi-layer `background`
// and a `border-image` shorthand read back composed from their per-layer
// longhands. The declared `background`
// composes one layer per image with the non-initial components (the colour
// rides the final layer), the computed `background` is Chromium 158's layered
// full form from the per-layer longhand lists, and a `border-image` reads
// back through the shorthand grammar's slash group. These exact strings are
// the graded probe's answers (tools/computed/
// 1147-layered-background-border-image-probe.py); jsdom 31's shorter forms
// lose the per-layer components, so where the two disagree Chromium's is
// pinned (the Phase 934 choice). The url() reads back as the absolute
// address it resolves to (the page's base is https://example.test/).
TEST(a_layered_background_and_a_border_image_read_back_from_their_longhands) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#rule {background: url(x.png),url(y.png) red; background-color: blue}"
              "#brule {border-image: url(img.png) 30 round}"
              "</style></head><body>"
              "<div id='layers' style='background: url(x.png),url(y.png) red; background-color: blue'></div>"
              "<div id='nocolor' style='background: url(x.png),url(y.png)'></div>"
              "<div id='kw' style='background: url(x.png) no-repeat 10px 20px, url(y.png) repeat-x blue'></div>"
              "<div id='grad' style='background: linear-gradient(red, blue), url(y.png) red'></div>"
              "<div id='three' style='background: url(x.png), url(y.png), url(z.png) no-repeat'></div>"
              "<div id='only' style='background: red'></div>"
              "<div id='longhand' style='background-image: url(x.png), url(y.png); background-color: blue'></div>"
              "<div id='bi' style='border-image: url(img.png) 30 round'></div>"
              "<div id='bi1' style='border-image: url(img.png) 30'></div>"
              "<div id='bi2' style='border-image: url(img.png) 30 / 10 / 5 round space'></div>"
              "<div id='bi3' style='border-image-source: url(img.png); border-image-slice: 30; border-image-repeat: round'></div>"
              "<div id='rule'></div><div id='brule'></div>"
              "<div id='nothing'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    auto declared = [&](const char* id, const char* property) {
        return page.js.eval(std::string("document.getElementById('") + id +
                            "').style.getPropertyValue('" + property + "')").to_string();
    };
    const std::string x = "url(\"https://example.test/x.png\")";
    const std::string y = "url(\"https://example.test/y.png\")";
    const std::string z = "url(\"https://example.test/z.png\")";
    const std::string img = "url(\"https://example.test/img.png\")";
    const std::string layer_form = " repeat scroll 0% 0% / auto padding-box border-box";

    // The layered shorthand composes computed from the per-layer longhands:
    // one layer per image, the colour prefixed to the last layer only.
    const std::string layers_computed =
        x + layer_form + ", rgb(0, 0, 255) " + y + layer_form;
    assert(read("layers", "background") == layers_computed);
    assert(read("rule", "background") == layers_computed);
    // A rule element's style object has no inline declarations, so the
    // declared read is empty there; on a style attribute the declared
    // shorthand composes the non-initial components (Chromium 158 and jsdom
    // 31 agree on its shape: position before repeat, colour last).
    assert(declared("layers", "background") == "url(\"x.png\"), url(\"y.png\") blue");
    assert(declared("rule", "background") == "");
    // The per-layer longhand lists: one entry per layer, `, ` between.
    assert(read("layers", "background-image") == x + ", " + y);
    assert(read("layers", "background-repeat") == "repeat, repeat");
    assert(read("layers", "background-attachment") == "scroll, scroll");
    assert(read("layers", "background-position") == "0% 0%, 0% 0%");
    assert(read("layers", "background-size") == "auto, auto");
    assert(read("layers", "background-origin") == "padding-box, padding-box");
    assert(read("layers", "background-clip") == "border-box, border-box");
    assert(read("layers", "background-color") == "rgb(0, 0, 255)");
    // A colourless list keeps the transparent colour visible on the last
    // layer of the computed text, and drops it from the declared one.
    assert(read("nocolor", "background") == x + layer_form + ", rgba(0, 0, 0, 0) " + y + layer_form);
    assert(declared("nocolor", "background") == "url(\"x.png\"), url(\"y.png\")");
    // Keyword positions and one-sided repeats stay per layer.
    assert(read("kw", "background") == x + " no-repeat scroll 10px 20px / auto padding-box border-box, "
           "rgb(0, 0, 255) " + y + " repeat-x scroll 0% 0% / auto padding-box border-box");
    assert(declared("kw", "background") == "url(\"x.png\") 10px 20px no-repeat, url(\"y.png\") repeat-x blue");
    // A gradient layer composes like any image; the declared read keeps the
    // gradient as written.
    assert(read("grad", "background") == "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))" + layer_form +
           ", rgb(255, 0, 0) " + y + layer_form);
    assert(declared("grad", "background") == "linear-gradient(red, blue), url(\"y.png\") red");
    // Three layers, and the transparent colour still read on the last layer
    // of the computed text; the declared read drops it.
    assert(read("three", "background") == x + layer_form + ", " + y + layer_form +
           ", rgba(0, 0, 0, 0) " + z + " no-repeat scroll 0% 0% / auto padding-box border-box");
    assert(declared("three", "background") == "url(\"x.png\"), url(\"y.png\"), url(\"z.png\") no-repeat");
    // A colour-only background composes the same full form as any other
    // single layer: the computed values are the same however it was written.
    assert(read("only", "background") == "rgb(255, 0, 0) none" + layer_form);
    assert(declared("only", "background") == "red");
    // Longhands written one at a time compose the computed shorthand and
    // answer no declared one.
    assert(read("longhand", "background") == layers_computed);
    assert(declared("longhand", "background") == "");

    // The border-image shorthand reads back through the shorthand grammar:
    // the source, the slice, then `/ width / outset`, then the repeat. The
    // omitted width and outset stand for their initial values.
    assert(declared("bi", "border-image") == "url(\"img.png\") 30 / 1 / 0 round");
    assert(read("bi", "border-image") == img + " 30 / 1 / 0 round");
    assert(read("bi", "border-image-source") == img);
    assert(read("bi", "border-image-slice") == "30");
    assert(read("bi", "border-image-width") == "1");
    assert(read("bi", "border-image-outset") == "0");
    assert(read("bi", "border-image-repeat") == "round");
    assert(declared("bi1", "border-image") == "url(\"img.png\") 30 / 1 / 0 stretch");
    assert(declared("bi2", "border-image") == "url(\"img.png\") 30 / 10 / 5 round space");
    // Written in a rule, the computed shorthand composes the same form and
    // the style object still has no inline declarations.
    assert(read("brule", "border-image") == img + " 30 / 1 / 0 round");
    assert(declared("brule", "border-image") == "");
    // Longhands written one at a time compose the computed shorthand with
    // the initial slash group, and answer no declared one; the width and
    // outset longhands read their initial values.
    assert(declared("bi3", "border-image") == "");
    assert(read("bi3", "border-image") == img + " 30 / 1 / 0 round");
    assert(read("bi3", "border-image-source") == img);
    assert(read("bi3", "border-image-slice") == "30");
    assert(read("bi3", "border-image-width") == "1");
    assert(read("bi3", "border-image-outset") == "0");
    assert(read("bi3", "border-image-repeat") == "round");
    // An element with no border-image declaration answers `none`.
    assert(declared("nothing", "border-image") == "");
    assert(read("nothing", "border-image") == "none");
}
