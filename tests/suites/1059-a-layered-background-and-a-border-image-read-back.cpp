// Phase 1059, finding 1059: a layered `background` and a `border-image` read
// back. Measured against jsdom 31.0.0 and Chromium 158.0.0 on a page whose
// base is https://example.test/. The two agree on a layered background's
// declared value and on every `border-image` whose parts are all written, on
// `none`, and on the source alone at the reset parts; where they split —
// Chromium filling the reset parts into the full form (`30 / 1 / 0 round`)
// and jsdom writing the shorter `30 round` — Chromium 158.0's strings are
// pinned and jsdom's are named beside them.
TEST(a_layered_background_and_a_border_image_read_back) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#sheet {background: url(x.png),url(y.png) red; background-color: blue}"
              "</style></head><body>"
              "<div id='sheet'></div>"
              "<div id='inline' style='background: url(x.png),url(y.png) red; background-color: blue'></div>"
              "<div id='b' style='border-image: url(img.png) 30 round'></div>"
              "<div id='c' style='border-image: url(img.png) 30'></div>"
              "<div id='d' style='border-image-source: url(img.png); border-image-slice: 30;"
              " border-image-repeat: round'></div>"
              "<div id='full' style='border-image: url(img.png) 30 fill / 2px / 3px round space'></div>"
              "<div id='none' style='border-image: none'></div>"
              "<div id='reset' style='border-image: url(img.png) 100%'></div>"
              "<div id='source-none' style='border-image: none 30'></div>"
              "<div id='plain'></div>"
              "<div id='parent' style='background: url(parent.png) 3px 4px / 5px 6px no-repeat fixed content-box padding-box rgb(10, 20, 30)'>"
              "<div id='mix'></div></div>"
              "<div id='invalid' style='border-image-source: url(old.png)'></div>"
              "<div id='wipe' style='border-image: url(x.png) 30 / 2px / 3px round'></div>"
              "<div id='border-reset' style='border: none'></div>"
              "<div id='trailing'></div>"
              "<style id='wipe-rule'>#wipe-rule { border-image: url(x.png) 30 / 2px / 3px round; }</style>"
              "<div id='sheet-wipe'></div>"
              "<div id='positions' style='background: none, none'></div>"
              "<div id='one-image' style='background: none, red; background-image: none'></div>"
              "<div id='two-images' style='background: red; background-image: none, none'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    auto declared = [&](const char* id, const char* property) {
        return page.js.eval(std::string("document.getElementById('") + id +
                            "').style.getPropertyValue('" + property + "')").to_string();
    };
    {
        // The layered shorthand reads back composed of its layers with
        // absolute urls and the colour that won, not as the text that was
        // stored (the relative urls it was written with). Chromium's full
        // layer string; jsdom writes `url("…/x.png"), url("…/y.png")
        // rgb(0, 0, 255)`. The longhands are what the two agree on.
        const std::string layered =
            "url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box, "
            "rgb(0, 0, 255) url(\"https://example.test/y.png\") repeat scroll 0% 0% / auto padding-box border-box";
        assert(read("sheet", "background") == layered);
        assert(read("inline", "background") == layered);
        assert(read("sheet", "background-image") ==
               "url(\"https://example.test/x.png\"), url(\"https://example.test/y.png\")");
        assert(declared("inline", "background") == "url(\"x.png\"), url(\"y.png\") blue");
        // A colour in an earlier layer is a parse error and the declaration
        // is dropped, as both references drop it.
        page.js.eval("document.getElementById('plain').setAttribute('style', "
                     "'background: red, url(x.png)')");
        assert(declared("plain", "background") == "");
    }
    {
        // `border-image` reads back in full: the source, the slice, and the
        // width and outset Chromium fills in. jsdom answers `url("img.png")
        // 30 round` and `url("img.png") 30` for the two shorthands.
        assert(declared("b", "border-image") == "url(\"img.png\") 30 / 1 / 0 round");
        assert(read("b", "border-image") == "url(\"https://example.test/img.png\") 30 / 1 / 0 round");
        assert(declared("c", "border-image") == "url(\"img.png\") 30 / 1 / 0 stretch");
        assert(read("c", "border-image") == "url(\"https://example.test/img.png\") 30 / 1 / 0 stretch");
        // The written parts are what both references write, word for word.
        assert(declared("full", "border-image") == "url(\"img.png\") 30 fill / 2px / 3px round space");
        assert(read("full", "border-image") ==
               "url(\"https://example.test/img.png\") 30 fill / 2px / 3px round space");
        // `none` at the reset parts is `none`, and the source alone is the
        // shorthand when every other part is at its reset value (both
        // references answer `url("x.png")` and `none` here).
        assert(declared("none", "border-image") == "none");
        assert(read("none", "border-image") == "none");
        assert(declared("reset", "border-image") == "url(\"img.png\")");
        // The computed value fills the reset parts wherever the source is
        // written (jsdom answers `url("https://example.test/img.png")`), and
        // a source of `none` is `none` on the computed side (jsdom answers
        // `30`).
        assert(read("reset", "border-image") == "url(\"https://example.test/img.png\") 100% / 1 / 0 stretch");
        assert(declared("source-none", "border-image") == "none 30 / 1 / 0 stretch");
        assert(read("source-none", "border-image") == "none");
    }
    {
        // The longhands set one at a time compose the same computed value
        // (Chromium's `… 30 / 1 / 0 round`; jsdom's `… 30 round`), while the
        // declared shorthand is `''` — both references leave it so, as they
        // leave `columns` whose longhands were set one at a time.
        assert(declared("d", "border-image") == "");
        assert(read("d", "border-image") == "url(\"https://example.test/img.png\") 30 / 1 / 0 round");
        // An unset part is its reset value inside the shorthand (both
        // references answer `1` and `0`), and a box with no `border-image` at
        // all computes `none` (both references answer `none`).
        assert(read("d", "border-image-width") == "1");
        assert(read("d", "border-image-outset") == "0");
        assert(read("plain", "border-image") == "none");
        assert(read("plain", "border-image-width") == "1");
    }
    {
        // The strict `<slice> / <width> [ / <outset> ]` grammar refuses a
        // length where slice needs a number, a negative width, and `fill`
        // followed by another slice. Refusal leaves an earlier declaration
        // intact. A trailing empty background layer is refused too.
        page.js.eval("document.getElementById('invalid').style.setProperty('border-image', 'url(new.png) 30px')");
        assert(declared("invalid", "border-image-source") == "url(\"old.png\")");
        page.js.eval("document.getElementById('invalid').style.setProperty('border-image', 'url(new.png) 30 / -2px')");
        assert(declared("invalid", "border-image-source") == "url(\"old.png\")");
        page.js.eval("document.getElementById('invalid').style.setProperty('border-image', 'url(new.png) 30 fill 40 / 2px')");
        assert(declared("invalid", "border-image-source") == "url(\"old.png\")");
        // Lander's returned `bim` page found these forms were accepted here
        // although Chromium refuses them. A rejected shorthand must leave
        // the earlier longhand untouched through the style setter.
        for (const char* bad : {
                 "red", "url(img.png) 30round", "30px / 10%", "none -1 / 2", "fill",
                 "30 fill 40 / 2 space", "url(img.png) 30 30 30 30 30",
                 "url(img.png) url(b.png)", "url(img.png), url(b.png)", "url(img.png) 30 /",
                 "url(img.png) / 2px", "100% / -1px", "1e2 / 2px / -1px", "0 / 2px / auto space"}) {
            page.js.eval(std::string("document.getElementById('invalid').style.setProperty('border-image', '") + bad + "')");
            assert(declared("invalid", "border-image-source") == "url(\"old.png\")");
        }
        page.js.eval("document.getElementById('trailing').style.setProperty('background', 'url(x.png),')");
        assert(declared("trailing", "background") == "");
        assert(page.js.eval("document.getElementById('trailing').style.cssText").to_string() == "");
    }
    {
        // A longhand `inherit` beside a layered background cannot be folded
        // into `background: inherit`: its other layer slots stay listed, while
        // the computed longhand lists clip to the inherited image count.
        page.js.eval("var m=document.getElementById('mix');"
                     "m.style.setProperty('background', 'conic-gradient(red, blue), "
                     "repeating-linear-gradient(45deg, red 0 10px, blue 10px 20px) 100% 100% / auto 50% repeat-y scroll');"
                     "m.style.setProperty('background-image', 'inherit');");
        assert(declared("mix", "background") == "");
        assert(page.js.eval("document.getElementById('mix').style.length").to_string() == "9");
        assert(read("mix", "background") ==
               "rgba(0, 0, 0, 0) url(\"https://example.test/parent.png\") repeat scroll 0% 0% / auto padding-box border-box");
        assert(read("mix", "background-position") == "0% 0%");
        assert(read("mix", "background-size") == "auto");
        assert(read("mix", "background-repeat") == "repeat");
        assert(read("mix", "background-attachment") == "scroll");
        assert(read("mix", "background-origin") == "padding-box");
        assert(read("mix", "background-clip") == "border-box");
    }
    {
        // CSSOM does not expose the synthesized initial position list from a
        // multi-layer shorthand as a declared longhand. Computed style still
        // has one position per image layer.
        assert(declared("positions", "background-position").empty());
        assert(read("positions", "background-position") == "0% 0%, 0% 0%");
        assert(page.js.eval("document.getElementById('positions').style.cssText").to_string() ==
               "background: none, none;");
    }
    {
        // A subsequent one-item image list truncates the background's other
        // layer lists for computed style (CSS Backgrounds 3 §2.1).
        assert(read("one-image", "background-image") == "none");
        assert(read("one-image", "background-position") == "0% 0%");
        assert(read("one-image", "background-size") == "auto");
        assert(read("one-image", "background-repeat") == "repeat");
        assert(read("one-image", "background-attachment") == "scroll");
        assert(read("one-image", "background-origin") == "padding-box");
        assert(read("one-image", "background-clip") == "border-box");
    }
    {
        // When the image longhand adds layers after a one-layer background,
        // the read-back keeps both explicit none images and the final color.
        assert(declared("two-images", "background") == "none, none red");
        assert(page.js.eval("document.getElementById('two-images').style.cssText").to_string() ==
               "background: none, none red;");
    }
    {
        // `all` erases the earlier border-image block in both an inline style
        // and a rule. A `border` shorthand reset does not invent a
        // `border-image` shorthand when one of its image longhands changes.
        page.js.eval("document.getElementById('wipe').style.setProperty('all', 'unset')");
        assert(page.js.eval("document.getElementById('wipe').style.cssText").to_string() == "all: unset;");
        page.js.eval("var r=document.getElementById('wipe-rule').sheet.cssRules[0]; r.style.setProperty('all', 'unset')");
        assert(page.js.eval("document.getElementById('wipe-rule').sheet.cssRules[0].cssText").to_string() ==
               "#wipe-rule { all: unset; }");
        page.js.eval("document.getElementById('border-reset').style.setProperty('border-image-source', 'initial')");
        assert(page.js.eval("document.getElementById('border-reset').style.cssText").to_string() ==
               "border-width: medium; border-style: none; border-color: currentcolor; "
               "border-image-source: initial; border-image-slice: 100%; border-image-width: 1; "
               "border-image-outset: 0; border-image-repeat: stretch;");
    }
}
