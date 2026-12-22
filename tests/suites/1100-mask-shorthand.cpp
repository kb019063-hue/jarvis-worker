// Phase 1100, finding 1100: the `mask` shorthand sets its longhands, and a
// layer that writes none takes the shorthand's reset value.
TEST(a_mask_shorthand_sets_its_longhands_and_resets_them) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#s1 { mask: none; mask-repeat: space; } "
              "#s2 { mask-repeat: space; mask: none; } "
              "#s3 { mask: none space; } "
              "#s4 { mask: bogus; }"
              "</style></head><body><div id='c'></div>"
              "<div id='s1'></div><div id='s2'></div><div id='s3'></div><div id='s4'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var c=document.getElementById('c');"
            "function d(n){return c.style.getPropertyValue(n)}"
            "function k(n){return getComputedStyle(c).getPropertyValue(n)}");
    auto set = [&](const char* text) {
        js.eval(std::string("c.style.cssText='';c.style.setProperty('mask',") + "\"" + text + "\")");
    };
    auto declared = [&](const char* name) { return js.eval(std::string("d('") + name + "')").to_string(); };
    auto computed = [&](const char* name) { return js.eval(std::string("k('") + name + "')").to_string(); };

    // `none` is the image and `repeat` the reset repeat, and the shorthand
    // reads back as the one component that is not an initial value.
    set("none");
    assert(declared("mask") == "none");
    assert(declared("mask-image") == "none");
    assert(declared("mask-repeat") == "repeat");
    assert(computed("mask-repeat") == "repeat");

    // A layer that writes a repeat gets it, and `none` -- the initial image --
    // is not part of the read-back. Chromium 158 reads `mask: none space` as
    // `space`, and `mask: none round no-repeat` as `round no-repeat`.
    set("none space");
    assert(declared("mask") == "space");
    assert(declared("mask-repeat") == "space");
    assert(computed("mask-repeat") == "space");
    set("none round no-repeat");
    assert(declared("mask") == "round no-repeat");
    assert(declared("mask-repeat") == "round no-repeat");

    // `repeat no-repeat` is one `<repeat-style>`, folded by the property's own
    // rules: the pair is `repeat-x`, and the shorthand reads it that way.
    set("none repeat no-repeat");
    assert(declared("mask-repeat") == "repeat-x");
    assert(declared("mask") == "repeat-x");

    // Two layers: each takes its own repeat, and a layer that writes no image
    // is the keyword `initial` there, which computes to `none` -- Chromium
    // 158's answer, which this engine gives since Phase 1288 made the six
    // other longhands properties (`mask: none, space` is `none, initial`).
    set("none,none");
    assert(declared("mask") == "none, none");
    assert(declared("mask-image") == "none, none");
    assert(declared("mask-repeat") == "repeat, repeat");
    set("none, space");
    assert(declared("mask") == "none, space");
    assert(declared("mask-image") == "none, initial");
    assert(declared("mask-repeat") == "repeat, space");
    assert(computed("mask-image") == "none, none");
    assert(computed("mask-repeat") == "repeat, space");

    // An image other than `none` is the layer's, and the reset repeat is not
    // written back.
    set("linear-gradient(red,blue) repeat");
    assert(declared("mask-image").rfind("linear-gradient(", 0) == 0);
    assert(declared("mask-repeat") == "repeat");
    assert(declared("mask") == declared("mask-image"));

    // `mask: repeat` is a layer of no image and the initial repeat, which is
    // `mask: none` read back.
    set("repeat");
    assert(declared("mask") == "none");
    assert(declared("mask-image") == "initial");

    // A CSS-wide keyword is every longhand's.
    set("inherit");
    assert(declared("mask") == "inherit");
    assert(declared("mask-image") == "inherit");
    assert(declared("mask-repeat") == "inherit");

    // `none / auto` is no mask: a size needs a position before its slash.
    js.eval("c.style.cssText='';c.style.setProperty('mask-repeat','round')");
    js.eval("c.style.setProperty('mask','none / auto')");
    assert(declared("mask") == "");
    assert(declared("mask-repeat") == "round");
    // A word no part of the grammar takes is no mask either.
    set("bogus");
    assert(declared("mask") == "");

    // A layer of a position alone is a layer: Chromium 158 keeps `mask: 0`
    // and reads it `0px center`, and `mask: cover` -- a size with no position
    // -- is no declaration at all. Since Phase 1288 the position is a property
    // of this engine too, so the layer keeps it.
    set("0");
    assert(declared("mask-image") == "initial");
    assert(declared("mask-repeat") == "repeat");
    assert(declared("mask-position") == "0px center");
    assert(declared("mask") == "0px center");
    js.eval("c.style.cssText='';c.style.setProperty('mask','cover')");
    assert(declared("mask") == "");
    assert(declared("mask-image") == "");

    // An empty reference is a reference: Chromium 158 keeps `mask: url()` as
    // `url("")`, and so does this engine. `url(a.png) url(b.png)` is two
    // references in one layer, which is none of them.
    set("url()");
    assert(declared("mask-image") == "url(\"\")");
    js.eval("c.style.cssText='';c.style.setProperty('mask','url(a.png) url(b.png)')");
    assert(declared("mask") == "");
    // Two sizes, and four bare position words, are no layer either: the value
    // is refused whole, so neither longhand is written.
    js.eval("c.style.setProperty('mask','none center / cover contain')");
    assert(declared("mask") == "");
    assert(declared("mask-repeat") == "");
    js.eval("c.style.setProperty('mask','none left right top bottom')");
    assert(declared("mask") == "");

    // A computed `mask` is its two longhands' text, as Chromium's is: `none`
    // when both are initial and `space` for a repeat of `space`.
    set("none");
    assert(computed("mask") == "none");
    set("space");
    assert(computed("mask") == "space");
    // `mask: repeat` then `mask: none` leaves the initial repeat and no image,
    // and the computed shorthand is `none` -- not the `repeat` it was.
    set("repeat");
    assert(computed("mask") == "none");
    set("none");
    assert(computed("mask") == "none");

    // A layer list and a longhand written after it: the list the longhand is
    // not of is cut to the images there are (`mask-repeat` is truncated to
    // them), while the shorthand still reads the list it was written with --
    // Chromium 158 reads `mask: none, none` with `mask-image: none` as
    // `none, none`, `none` and `repeat`.
    js.eval("c.style.cssText='';c.setAttribute('style','mask: none, none');c.style.setProperty('mask-image','none')");
    assert(declared("mask") == "none, none");
    assert(declared("mask-image") == "none");
    assert(declared("mask-repeat") == "repeat, repeat");
    assert(computed("mask-image") == "none");
    assert(computed("mask-repeat") == "repeat");
    // `mask` still reads the list it was written with, and `cssText` is the
    // shorthand alone -- Chromium 158's answer, whose text drops a longhand it
    // keeps. The style attribute *is* the declaration set here, so it cannot:
    // a copy made from it would compute `mask-image: none, none`. The attribute
    // writes the shorthand and, after it, the longhand that differs, which
    // reads back into the same two longhands and the mark (Phase 1100 wrote the
    // two longhands alone; Phase 1200 wrote the shorthand beside them, and a
    // copy reads `mask` as the browser does).
    assert(js.eval("c.style.cssText").to_string() == "mask: none, none;");
    assert(js.eval("c.getAttribute('style')").to_string() == "mask: none, none; mask-image: none;");
    // A copy made from that text knows a `mask` was written, and computes the
    // same two longhands as the element it was copied from.
    js.eval("var k=c.cloneNode(false);document.body.appendChild(k)");
    assert(declared("mask") == "none, none");
    assert(js.eval("k.style.mask").to_string() == "none, none");
    assert(js.eval("getComputedStyle(k).getPropertyValue('mask-image')").to_string() == "none");
    assert(js.eval("getComputedStyle(k).getPropertyValue('mask-repeat')").to_string() == "repeat");
    // Eight longhands, and no ninth: Chromium 158 also lists the position
    // twice under its `-webkit-mask-position-x`/`-y` names, which this engine
    // has no properties for.
    assert(js.eval("k.style.length").to_string() == "8");

    // Two longhands set one at a time are two declarations, not a `mask`:
    // `cssText` writes them, and the shorthand reads `""` -- Chromium 158's
    // answer, and the landing session's return of 14 December.
    js.eval("c.style.cssText='';c.style.maskImage='linear-gradient(red, blue)';c.style.maskRepeat='round'");
    assert(declared("mask") == "");
    assert(js.eval("c.style.cssText").to_string() ==
           "mask-image: linear-gradient(red, blue); mask-repeat: round;");
    // A `mask` written after them stands, and it is the shorthand that is
    // written again.
    js.eval("c.style.mask='none'");
    assert(declared("mask") == "none");
    assert(js.eval("c.style.cssText").to_string() == "mask: none;");
    // A refused `mask` changes nothing: the two declarations are what stands.
    js.eval("c.style.cssText='';c.style.maskImage='linear-gradient(red, blue)';"
            "c.style.maskRepeat='round';c.style.mask='cover'");
    assert(declared("mask") == "");
    assert(js.eval("c.style.cssText").to_string() ==
           "mask-image: linear-gradient(red, blue); mask-repeat: round;");
    // A longhand taken away leaves no shorthand to read, and removing the
    // shorthand takes its longhands with it.
    js.eval("c.style.mask='none';c.style.removeProperty('mask-image')");
    assert(declared("mask") == "");
    js.eval("c.style.cssText='';c.style.mask='none';c.style.removeProperty('mask')");
    assert(declared("mask") == "");
    assert(js.eval("c.style.cssText").to_string() == "");

    // The cascade: a longhand after the shorthand wins, and a shorthand after
    // the longhand resets it -- the reset is the point of the shorthand.
    assert(js.eval("getComputedStyle(document.getElementById('s1')).maskRepeat").to_string() == "space");
    assert(js.eval("getComputedStyle(document.getElementById('s2')).maskRepeat").to_string() == "repeat");
    assert(js.eval("getComputedStyle(document.getElementById('s3')).maskRepeat").to_string() == "space");
    assert(js.eval("document.getElementById('s4').style.maskRepeat").to_string() == "");
}
