// Phase 1149, finding 1149: a `mask-image` that is no `<image>` list is no
// declaration at all. Chromium 158 refuses `bogus`, `20px`, `red`,
// `no-repeat` and the rest, and keeps what the style object already held —
// through the accessor, through `setProperty` (with no `!important` left
// behind), through a declaration text and through a sheet's own text.
TEST(a_mask_image_that_is_no_image_is_refused) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>"
              "<style id='sh'>#r { }</style>"
              "<style>#q { mask-image: bogus; color: red; } "
              "#w { mask-repeat: bogus; color: red; } "
              "#v { mask-image: linear-gradient(red, blue), none; }</style>"
              "</head><body><div id='c'></div><div id='r'></div><div id='q'></div>"
              "<div id='w'></div><div id='v'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var c=document.getElementById('c');"
            "var rule=document.getElementById('sh').sheet.cssRules[0];"
            "var G='linear-gradient(red, blue)';");
    auto eval = [&](const char* code) { return js.eval(code).to_string(); };

    // The value that was there stays, unread and uncomputed alike: the
    // answer to `bogus` is the `G` written before it, not `bogus`.
    assert(eval("c.style.cssText='';c.style.maskImage=G;c.style.maskImage='bogus';c.style.maskImage") ==
           "linear-gradient(red, blue)");
    assert(eval("c.style.cssText") == "mask-image: linear-gradient(red, blue);");
    assert(eval("''+getComputedStyle(c).maskImage") == "linear-gradient(red, blue)");
    // A property this engine has no value for answers `""`, and the refused
    // one wrote nothing there either.
    assert(eval("c.style.cssText='';c.style.maskImage='bogus';c.style.getPropertyValue('mask-image')") == "");
    assert(eval("c.style.cssText") == "");
    assert(eval("''+getComputedStyle(c).maskImage") == "none");

    // Every value that is no image is refused, one by one: a keyword, a
    // length, a colour, a repeat, a string, a gradient with no arguments, a
    // list with one good layer and one bad, and a gradient with a repeat
    // written beside it (which is what `mask` takes and `mask-image` does not).
    for (const char* value : {"bogus", "20px", "red", "no-repeat", "'a.png'", "linear-gradient()",
                              "none, bogus", "linear-gradient(red, blue) repeat"}) {
        js.eval(std::string("c.style.cssText='';c.style.maskImage=G;c.style.maskImage=") +
                "\"" + value + "\"");
        assert(eval("c.style.maskImage") == "linear-gradient(red, blue)");
        assert(eval("c.style.cssText") == "mask-image: linear-gradient(red, blue);");
    }

    // What is an image is kept, and the `<image>#` list is written back with
    // one space after each comma.
    assert(eval("c.style.cssText='';c.style.maskImage='none';c.style.cssText") == "mask-image: none;");
    assert(eval("c.style.cssText='';c.style.maskImage='none, none';c.style.maskImage") == "none, none");
    assert(eval("c.style.cssText='';c.style.maskImage=G;c.style.maskImage") ==
           "linear-gradient(red, blue)");
    assert(eval("c.style.cssText='';c.style.maskImage='url(a.png)';c.style.maskImage") == "url(\"a.png\")");
    // `url()` with nothing in it is a reference all the same; a gradient with
    // nothing in it is not an image.
    assert(eval("c.style.cssText='';c.style.maskImage='url()';c.style.maskImage") == "url(\"\")");
    assert(eval("c.style.cssText='';c.style.maskImage=G+', none';c.style.maskImage") ==
           "linear-gradient(red, blue), none");

    // A value with a `var()` anywhere is not checked: CSS Variables 1 §3
    // leaves it to computed-value time, and Chromium 158 keeps `bogus
    // var(--x)` as it was written.
    assert(eval("c.style.cssText='';c.style.maskImage='var(--x)';c.style.maskImage") == "var(--x)");
    assert(eval("c.style.cssText='';c.style.maskImage='bogus var(--x)';c.style.cssText") ==
           "mask-image: bogus var(--x);");

    // The shorthand's other longhand has the same look: `bogus` is refused.
    assert(eval("c.style.cssText='';c.style.maskRepeat='round';c.style.maskRepeat='bogus';"
                "c.style.cssText") == "mask-repeat: round;");

    // `setProperty` refuses it too, and no priority is left behind.
    assert(eval("c.style.cssText='';c.style.setProperty('mask-image','bogus','important');c.style.cssText") == "");
    assert(eval("''+c.style.getPropertyPriority('mask-image')") == "");
    assert(eval("''+c.style.length") == "0");
    js.eval("c.style.cssText='';c.style.setProperty('mask-image','bogus')");
    assert(eval("c.style.cssText") == "");
    // The prefixed name is the plain one (#1134), so the refusal is the same.
    assert(eval("c.style.cssText='';c.style.setProperty('-webkit-mask-image','bogus','important');"
                "c.style.cssText") == "");
    assert(eval("''+c.style.getPropertyPriority('mask-image')") == "");
    assert(eval("''+c.style.length") == "0");

    // A declaration text drops it and keeps the rest, in the order written.
    assert(eval("c.style.cssText='mask-image: bogus; color: red';c.style.cssText") == "color: red;");
    assert(eval("''+c.style.length") == "1");
    assert(eval("''+c.style[0]") == "color");
    assert(eval("c.style.cssText='-webkit-mask-image: bogus; color: red';c.style.cssText") == "color: red;");
    assert(eval("''+c.style.length") == "1");
    js.eval("c.style.cssText='color: red; mask-image: bogus'");
    assert(eval("c.style.cssText") == "color: red;");
    // A good value beside it is kept, and the property reads as written.
    assert(eval("c.style.cssText='mask-image: none; color: red';c.style.cssText") ==
           "mask-image: none; color: red;");

    // A `mask` written before it still reads as the list it was: the longhand
    // that is refused did not become one, so the shorthand is not one short.
    assert(eval("c.style.cssText='';c.style.mask=G+' round';c.style.maskImage='bogus';c.style.mask") ==
           "linear-gradient(red, blue) round");
    assert(eval("c.style.cssText") == "mask: linear-gradient(red, blue) round;");
    assert(eval("''+c.style.maskRepeat") == "round");
    // A copy made of that text answers the same, which is where the loss of
    // 15 December's page `mm` showed (`bogus` in a longhand left no shorthand
    // to read).
    js.eval("var d=document.createElement('div');document.body.appendChild(d);"
            "d.style.cssText=c.style.cssText;");
    assert(js.eval("''+d.style.mask").to_string() == "linear-gradient(red, blue) round");

    // A rule's own style object refuses it, and the rule's text stands.
    assert(eval("rule.style.maskImage='bogus';rule.style.cssText") == "");
    assert(eval("rule.cssText") == "#r { }");
    assert(eval("''+getComputedStyle(document.getElementById('r')).maskImage") == "none");
    assert(eval("rule.style.maskImage=G;rule.style.maskImage='bogus';rule.style.cssText") ==
           "mask-image: linear-gradient(red, blue);");
    assert(eval("rule.cssText") == "#r { mask-image: linear-gradient(red, blue); }");

    // A sheet's own text is parsed the same way: the declaration is dropped
    // and the one beside it stays, and the element computes the initial one.
    assert(eval("''+getComputedStyle(document.getElementById('q')).maskImage") == "none");
    assert(eval("document.styleSheets[1].cssRules[0].style.cssText") == "color: red;");
    assert(eval("document.styleSheets[1].cssRules[0].cssText") == "#q { color: red; }");
    assert(eval("''+document.styleSheets[1].cssRules[0].style.maskImage") == "");
    // `mask-repeat` in a sheet, the same look.
    assert(eval("''+getComputedStyle(document.getElementById('w')).maskRepeat") == "repeat");
    assert(eval("document.styleSheets[1].cssRules[1].style.cssText") == "color: red;");
    assert(eval("document.styleSheets[1].cssRules[1].cssText") == "#w { color: red; }");
    // A good declaration in a sheet is kept and computed as ever.
    assert(eval("''+getComputedStyle(document.getElementById('v')).maskImage") ==
           "linear-gradient(red, blue), none");
}
