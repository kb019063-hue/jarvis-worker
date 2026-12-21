// Phase 1200, finding 1200: a `mask` whose text does not read back into the
// two longhands it stands for is still written, with the longhand that differs
// after it, so the style attribute -- which *is* the declaration set -- reads
// back into the same two longhands and the mark, and a copy made from it reads
// `mask` as Chromium 158 does (task 1125, the loss #1100 wrote down).
TEST(a_copy_made_from_the_attribute_reads_mask) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#r1 { mask: none, none; mask-image: none } "
              "#r2 { mask: none, none; mask-repeat: space }"
              "</style></head><body><div id='c'></div>"
              "<div id='r1'></div><div id='r2'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var c=document.createElement('div');document.body.appendChild(c);"
            "function d(n){return c.style.getPropertyValue(n)}"
            "function k(n){return getComputedStyle(c).getPropertyValue(n)}"
            "function shoot(){var x=c.cloneNode(false);document.body.appendChild(x);return x}");
    auto set = [&](const char* name, const char* value) {
        js.eval(std::string("c.style.cssText='';c.style.setProperty('") + name + "','" + value + "')");
    };
    auto ev = [&](const char* code) { return js.eval(code).to_string(); };
    auto d = [&](const char* name) { return js.eval(std::string("d('") + name + "')").to_string(); };
    auto k = [&](const char* name) { return js.eval(std::string("k('") + name + "')").to_string(); };

    // The shape the task names: a two-layer `mask` whose `mask-image` is then
    // cut to one layer. The attribute is the declaration set, so it cannot
    // drop the longhand the way a rule's text does -- it writes the shorthand
    // and after it the longhand that differs, which reads back into the same
    // two longhands and the mark.
    set("mask", "none, none");
    js.eval("c.style.maskImage='none'");
    assert(ev("c.getAttribute('style')") == "mask: none, none; mask-image: none;");
    // `cssText` is the shorthand alone, as Chromium 158's is; the attribute
    // is what carries the longhand after it, because it is read again.
    assert(ev("c.style.cssText") == "mask: none, none;");
    assert(d("mask") == "none, none");
    assert(d("mask-image") == "none");
    assert(d("mask-repeat") == "repeat, repeat");
    assert(k("mask-image") == "none");
    assert(k("mask-repeat") == "repeat");
    // A copy made from that text knows a `mask` was written, and computes the
    // same two longhands as the element it was copied from.
    js.eval("var a=shoot()");
    assert(ev("a.style.mask") == "none, none");
    assert(ev("a.getAttribute('style')") == "mask: none, none; mask-image: none;");
    assert(ev("getComputedStyle(a).getPropertyValue('mask-image')") == "none");
    assert(ev("getComputedStyle(a).getPropertyValue('mask-repeat')") == "repeat");
    assert(ev("a.style.length") == "8");

    // The longhand that differs need not be `mask-image`: a `mask-repeat`
    // written after the shorthand is the one the composed text does not give
    // back, and it is written after the shorthand.
    set("mask", "none, none");
    js.eval("c.style.maskRepeat='space'");
    assert(ev("c.getAttribute('style')") == "mask: space, none; mask-repeat: space;");
    assert(ev("c.style.mask") == "space, none");
    assert(d("mask-image") == "none, none");
    assert(d("mask-repeat") == "space");
    js.eval("var b=shoot()");
    assert(ev("b.style.mask") == "space, none");
    assert(ev("getComputedStyle(b).getPropertyValue('mask-image')") == "none, none");
    assert(ev("getComputedStyle(b).getPropertyValue('mask-repeat')") == "space, space");

    // A layer that names a repeat and one that does not: the image is cut to
    // one layer and the repeat list keeps two.
    set("mask", "none, space");
    js.eval("c.style.maskImage='none'");
    assert(ev("c.getAttribute('style')") == "mask: none, space; mask-image: none;");
    js.eval("var e=shoot()");
    assert(ev("e.style.mask") == "none, space");
    assert(ev("getComputedStyle(e).getPropertyValue('mask-repeat')") == "repeat");

    // A gradient layer and a `none`: the image is cut, the repeat stays.
    set("mask", "linear-gradient(red, blue) round, none");
    js.eval("c.style.maskImage='none'");
    assert(ev("c.getAttribute('style')") == "mask: round, none; mask-image: none;");
    js.eval("var f=shoot()");
    assert(ev("f.style.mask") == "round, none");
    assert(ev("getComputedStyle(f).getPropertyValue('mask-repeat')") == "round");

    // `-webkit-mask` is the other name of the same property, and the same text.
    js.eval("c.style.cssText='';c.style.webkitMask='none, none';c.style.webkitMaskImage='none'");
    assert(ev("c.style.cssText") == "mask: none, none;");
    assert(ev("c.getAttribute('style')") == "mask: none, none; mask-image: none;");
    js.eval("var g=shoot()");
    assert(ev("g.style.mask") == "none, none");

    // What does not move: a `mask` whose text reads back is written alone.
    set("mask", "none, none");
    assert(ev("c.getAttribute('style')") == "mask: none, none;");
    assert(ev("c.style.mask") == "none, none");
    set("mask", "none");
    assert(ev("c.getAttribute('style')") == "mask: none;");
    set("mask", "none space");
    assert(ev("c.getAttribute('style')") == "mask: space;");
    // Two longhands set one at a time are two declarations, not a `mask`: no
    // mark, no shorthand, and the text is the two longhands as they were.
    js.eval("c.style.cssText='';c.style.maskImage='linear-gradient(red, blue)';c.style.maskRepeat='round'");
    assert(ev("c.getAttribute('style')") ==
           "mask-image: linear-gradient(red, blue); mask-repeat: round;");
    assert(ev("c.style.mask") == "");
    js.eval("var h=shoot()");
    assert(ev("h.style.mask") == "");
    // A `mask` written after them stands, and it is the shorthand that is
    // written again.
    js.eval("c.style.mask='none'");
    assert(ev("c.getAttribute('style')") == "mask: none;");

    // A rule's text is not read back from a string the way the attribute is:
    // the declarations live in the rule, so its text is the shorthand alone --
    // `#r1 { mask: none, none; }`, Chromium 158's answer, though the longhand
    // it does not write is still the rule's.
    js.eval("var sh=document.styleSheets[0]");
    assert(ev("sh.cssRules[0].cssText") == "#r1 { mask: none, none; }");
    assert(ev("sh.cssRules[0].style.mask") == "none, none");
    assert(ev("sh.cssRules[0].style.maskImage") == "none");
    assert(ev("sh.cssRules[0].style.maskRepeat") == "repeat, repeat");
    assert(ev("sh.cssRules[1].cssText") == "#r2 { mask: space, none; }");
    assert(ev("sh.cssRules[1].style.mask") == "space, none");
    // The cascade is untouched: a sheet's `mask` still computes its longhands.
    assert(ev("getComputedStyle(document.getElementById('r1')).maskImage") == "none");
    assert(ev("getComputedStyle(document.getElementById('r1')).maskRepeat") == "repeat");
    assert(ev("getComputedStyle(document.getElementById('r2')).maskRepeat") == "space, space");
}
