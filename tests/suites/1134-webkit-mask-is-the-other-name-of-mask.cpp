// Phase 1134, finding 1134: `-webkit-mask` and its two longhands are the
// other names of `mask`, `mask-image` and `mask-repeat` -- read, written,
// removed and serialized as the plain names, as Chromium 158 does.
TEST(webkit_mask_is_the_other_name_of_mask) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#r { -webkit-mask: linear-gradient(red, blue) round; } "
              "#s { mask: none space; }"
              "</style></head><body><div id='c'></div><div id='r'></div>"
              "<div id='s'></div><div id='a' style='-webkit-mask: none'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var c=document.getElementById('c');"
            "var G='linear-gradient(red, blue)';");
    auto eval = [&](const char* code) { return js.eval(code).to_string(); };
    auto declared = [&](const char* name) { return js.eval(std::string("c.style.getPropertyValue('") + name + "')").to_string(); };

    // The accessor of the prefixed name stands for `mask`: it writes the
    // shorthand, the text is the plain name, and both names read it.
    assert(eval("c.style.cssText='';c.style.webkitMask=G+' round';c.style.cssText") ==
           "mask: linear-gradient(red, blue) round;");
    assert(declared("mask") == "linear-gradient(red, blue) round");
    assert(declared("-webkit-mask") == "linear-gradient(red, blue) round");
    assert(eval("c.style.mask") == "linear-gradient(red, blue) round");
    assert(eval("c.style.webkitMask") == "linear-gradient(red, blue) round");
    // Chromium 158 has the capital too, and both spellings write one property.
    assert(eval("c.style.WebkitMask") == "linear-gradient(red, blue) round");
    assert(declared("mask-image") == "linear-gradient(red, blue)");
    assert(declared("mask-repeat") == "round");
    // The eight longhands `mask` sets since Phase 1288 (Chromium 158 lists a
    // ninth, its `-webkit-mask-position-x`/`-y` pair, which this engine has no
    // properties for).
    assert(eval("''+c.style.length") == "8");

    // A longhand by its prefixed name is the plain longhand, and the shorthand
    // was not written, so it reads `""`.
    assert(eval("c.style.cssText='';c.style.webkitMaskImage=G;c.style.cssText") ==
           "mask-image: linear-gradient(red, blue);");
    assert(declared("mask") == "");
    assert(declared("-webkit-mask-image") == "linear-gradient(red, blue)");
    assert(eval("c.style.cssText='';c.style.webkitMaskRepeat='round';c.style.cssText") ==
           "mask-repeat: round;");
    assert(declared("mask") == "");
    assert(declared("-webkit-mask-repeat") == "round");

    // What the prefixed names write the plain names read, and the other way.
    assert(eval("c.style.cssText='';c.style.setProperty('-webkit-mask-image',G);c.style.maskImage") ==
           "linear-gradient(red, blue)");
    assert(eval("c.style.cssText='';c.style.mask=G+' space';c.style.webkitMask") ==
           "linear-gradient(red, blue) space");
    assert(declared("-webkit-mask-repeat") == "space");

    // Removing the shorthand by the other name removes the `mask`: the text is
    // empty and the longhands are gone (the return of 15 December's page `mm`).
    assert(eval("c.style.cssText='';c.style.mask=G+' round';c.style.removeProperty('-webkit-mask');"
                "c.style.cssText") == "");
    assert(declared("mask-image") == "");
    assert(declared("mask-repeat") == "");

    // Removing a longhand by the other name removes that longhand, and the
    // shorthand, one longhand short, is no shorthand: the seven longhands it
    // still sets are written, as Chromium 158 writes them since `mask` has
    // eight of them.
    assert(eval("c.style.cssText='';c.style.mask=G+' round';"
                "c.style.removeProperty('-webkit-mask-image');c.style.cssText") ==
           "mask-position: 0% 0%; mask-size: auto; mask-repeat: round; mask-origin: border-box; "
           "mask-clip: border-box; mask-composite: add; mask-mode: match-source;");
    assert(declared("-webkit-mask-image") == "");
    assert(declared("mask") == "");

    // A text written with the prefixed names is read and written back as the
    // plain ones, and a value the grammar refuses writes nothing.
    assert(eval("c.style.cssText='-webkit-mask: none; color: red';c.style.cssText") ==
           "mask: none; color: red;");
    assert(eval("c.style.cssText='';c.style.webkitMask='cover';c.style.cssText") == "");
    // An empty string writes nothing, as it does for `mask`.
    assert(eval("c.style.cssText='';c.style.webkitMask=G;c.style.webkitMask='';c.style.cssText") == "");
    // `!important` written by the prefixed name is the shorthand's, by either
    // name's reading.
    assert(eval("c.style.cssText='';c.style.setProperty('-webkit-mask','space','important');"
                "c.style.cssText") == "mask: space !important;");
    assert(eval("c.style.getPropertyPriority('mask')") == "important");
    assert(eval("c.style.getPropertyPriority('-webkit-mask')") == "important");

    // A style attribute that writes the prefixed name keeps what it wrote and
    // reads as the plain one.
    assert(eval("document.getElementById('a').getAttribute('style')") == "-webkit-mask: none");
    assert(eval("document.getElementById('a').style.cssText") == "mask: none;");
    assert(eval("document.getElementById('a').style.webkitMask") == "none");

    // A rule's declaration, its text and its style object: the sheet writes
    // the plain name, and both names read the shorthand from the rule.
    assert(eval("document.styleSheets[0].cssRules[0].cssText") ==
           "#r { mask: linear-gradient(red, blue) round; }");
    assert(eval("''+document.styleSheets[0].cssRules[0].style.mask") ==
           "linear-gradient(red, blue) round");
    assert(eval("''+document.styleSheets[0].cssRules[0].style.webkitMask") ==
           "linear-gradient(red, blue) round");

    // What the rule computes is what a `mask` rule computes, and both names
    // answer it -- the gradient's colours computed, as Chromium 158 computes
    // them (`linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))`).
    assert(eval("getComputedStyle(document.getElementById('r')).getPropertyValue('-webkit-mask')") ==
           "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) round");
    assert(eval("getComputedStyle(document.getElementById('r')).webkitMaskImage") ==
           "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))");
    assert(eval("''+getComputedStyle(document.getElementById('r')).maskRepeat") == "round");
    assert(eval("''+getComputedStyle(document.getElementById('s')).webkitMask") == "space");
    assert(eval("''+getComputedStyle(document.getElementById('s')).webkitMaskRepeat") == "space");
}
