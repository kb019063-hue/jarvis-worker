// Phase 1000's send-back: a layered `background` written through
// `setProperty`, then one image reset through `setProperty` too. The
// attribute after the second write held a collapsed shorthand with two
// layers and one image, which re-parsed as *two* `none` images: the block
// then answered `none, none` for the image and two entries for every list
// where Chromium 158 answers one (`none`, `0% 0%`, `scroll`, ...). The
// collapse must refuse to write text that does not read back as the same
// longhands, and a list cut down to a single entry still computes like a
// single value -- `left top` reads `0% 0%`, not its own text.
TEST(a_layered_background_cut_to_one_image_reads_one_layer) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='cut'></div><div id='plain'></div>"
              "</body></html>");
    const std::string layered =
        "linear-gradient(red,blue) left top / 20px 30px repeat-x, "
        "linear-gradient(black, white) right bottom / cover no-repeat blue";
    // The two doors differ in what they keep: `setProperty` expands into the
    // longhands, an attribute re-parses the text it was given.
    page.js.eval("var e = document.getElementById('cut');"
                 "e.style.setProperty('background', '" + layered + "', '');"
                 "e.style.setProperty('background-image', 'none');");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    // One image means one layer, in every list (CSS Backgrounds 3 §2.10.1).
    // The layer that survives is the *first* one, so the values are the top
    // layer's, not the initial ones: Chromium 158 answers `20px 30px`,
    // `repeat-x` and `0% 0%` here, not `auto`, `repeat` and the initial text.
    assert(read("cut", "background-image") == "none");
    assert(read("cut", "background-position") == "0% 0%");
    assert(read("cut", "background-size") == "20px 30px");
    assert(read("cut", "background-repeat") == "repeat-x");
    assert(read("cut", "background-attachment") == "scroll");
    assert(read("cut", "background-origin") == "padding-box");
    assert(read("cut", "background-clip") == "border-box");
    assert(read("cut", "background-color") == "rgb(0, 0, 255)");
    // The attribute must not claim two layers either: a shorthand with more
    // layers than images would re-parse as one invented `none` per layer.
    const std::string attribute =
        page.js.eval("document.getElementById('cut').getAttribute('style')").to_string();
    assert(attribute.find("background: ") == std::string::npos);
    // An author-written image-less two-layer shorthand is still two layers in
    // the browser; only a *stored* list cut down to one image is one layer.
    page.js.eval("document.getElementById('plain').setAttribute('style',"
                 "'background: left top / 20px 30px repeat-x, right bottom / cover no-repeat blue');");
    assert(read("plain", "background-image") == "none, none");
    // A computed position is a percentage on every layer, not the keyword the
    // author wrote: Chromium 158 answers `0% 0%, 100% 100%` here (the raw
    // `left top, right bottom` was this suite's own reading, corrected against
    // the browser on 14 December 2026).
    assert(read("plain", "background-position") == "0% 0%, 100% 100%");
}
