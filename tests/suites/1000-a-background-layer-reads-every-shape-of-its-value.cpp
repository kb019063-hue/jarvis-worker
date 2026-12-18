// Phase 1000's second send-back: four shapes of a `background` shorthand that
// the layer reader refused or misread, each measured against Chromium 158 on
// the Lander's `bgc` page (864 declarations, 10,369 answers) on 11 December
// 2026. Every string here is Chromium's.
//
// 1. A slash inside a colour function is the colour's, not the separator
//    between a position and a size: `rgb(1 2 3 / 50%)` is one component.
//    Taking its slash for the separator made the colour unreadable, so the
//    layer's colour fell back to `transparent` and the computed value with it
//    -- a fault of the base carried forward, and 26 answers worse than the
//    base on the page.
// 2. `image-set()` is an `<image>` like a `url()` and a gradient. The image
//    slot tested only for "url( or gradient(", so an `image-set()` layer was
//    refused whole and the shorthand read back empty.
// 3. `background-repeat` takes two keywords, one per axis: `repeat no-repeat`
//    folds to `repeat-x` and `space round` stays a pair. One slot could not
//    hold the second, so the layer was refused.
// 4. `background-size: auto auto` computes to `auto` -- CSSOM folds a size
//    whose two axes agree.
TEST(a_background_layer_reads_every_shape_of_its_value) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              // The slash inside a colour: one component, whatever its function.
              "#slash {background: rgb(1 2 3 / 50%)}"
              "#slash2 {background: hsl(120 100% 25% / 50%)}"
              "#slash3 {background: url(a.png) 1px 2px / 3px rgb(1 2 3 / 50%)}"
              // An image-set is an image.
              "#set {background: image-set(\"a.png\" 1x) border-box text}"
              "#set2 {background: right 10px bottom 20px / auto 50% image-set(\"a.png\" 1x) border-box text}"
              // Two repeat keywords, one per axis.
              "#rep {background: url(a.png) repeat no-repeat}"
              "#rep2 {background: url(a.png) space round}"
              "#rep3 {background: url(a.png) no-repeat repeat}"
              // A size whose axes agree folds.
              "#size {background: none left top / auto auto}"
              "</style></head><body>"
              "<div id='slash'></div><div id='slash2'></div><div id='slash3'></div>"
              "<div id='set'></div><div id='set2'></div>"
              "<div id='rep'></div><div id='rep2'></div><div id='rep3'></div>"
              "<div id='size'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    // 1. The colour the function says, not `transparent`.
    assert(read("slash", "background-color") == "rgba(1, 2, 3, 0.5)");
    assert(read("slash2", "background-color") == "rgba(0, 128, 0, 0.5)");
    // The slash that *is* the size separator still splits: 3px is the size.
    assert(read("slash3", "background-color") == "rgba(1, 2, 3, 0.5)");
    // The size itself is asked only for the split: one axis written is one
    // axis answered here, where Chromium widens it to `3px auto`. That
    // widening is a separate matter and is not this phase's to change.
    assert(read("slash3", "background-position") == "1px 2px");
    // 2. The image is kept, and its boxes are the layer's.
    // The image is *recognised*: a `url()` inside an `image-set()` is not
    // rewritten to `url("a.png") 1dppx` the way Chromium writes it, which is
    // a separate matter; what this pins is that the layer survives whole and
    // keeps the boxes it was written with.
    assert(read("set", "background-image").rfind("image-set(", 0) == 0);
    assert(read("set", "background-clip") == "text");
    assert(read("set2", "background-image").rfind("image-set(", 0) == 0);
    assert(read("set2", "background-clip") == "text");
    assert(read("set2", "background-size") == "auto 50%");
    // 3. A pair folds where the standard says it can, and stays a pair otherwise.
    assert(read("rep", "background-repeat") == "repeat-x");
    assert(read("rep2", "background-repeat") == "space round");
    assert(read("rep3", "background-repeat") == "repeat-y");
    // 4. Two agreeing axes are one value.
    assert(read("size", "background-size") == "auto");
}
