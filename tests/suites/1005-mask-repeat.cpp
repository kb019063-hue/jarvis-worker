// Phase 1005: mask-repeat declaration grammar and computed lists.
TEST(mask_repeat_cssom_declarations_and_computed_layers) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#p { mask-repeat: space, round, no-repeat; mask-image: none, none; } "
              "#sheet { mask-repeat: no-repeat   repeat; } "
              "#bad { mask-repeat: space,; }"
              "</style></head><body><div id='p'><span id='c'></span></div>"
              "<div id='sheet'></div><div id='bad'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var p=document.getElementById('p'),c=document.getElementById('c'); "
            "function computed(){return getComputedStyle(c).getPropertyValue('mask-repeat')} "
            "function declared(){return c.style.getPropertyValue('mask-repeat')}");
    assert(js.eval("computed()").to_string() == "repeat");
    assert(js.eval("getComputedStyle(document.getElementById('sheet')).maskRepeat").to_string() == "repeat-y");
    assert(js.eval("getComputedStyle(document.getElementById('bad')).maskRepeat").to_string() == "repeat");
    js.eval("c.style.maskRepeat='REPEAT  no-repeat'");
    assert(js.eval("declared()").to_string() == "repeat-x");
    assert(js.eval("c.style.maskRepeat").to_string() == "repeat-x");
    assert(js.eval("computed()").to_string() == "repeat-x");
    js.eval("c.style.setProperty('mask-repeat','space round, repeat repeat, no-repeat repeat')");
    assert(js.eval("declared()").to_string() == "space round, repeat, repeat-y");
    assert(js.eval("computed()").to_string() == "space round");
    js.eval("c.style.setProperty('mask-image','none, none, none, none')");
    assert(js.eval("computed()").to_string() == "space round, repeat, repeat-y, space round");
    js.eval("c.style.setProperty('mask-repeat','none')");
    assert(js.eval("declared()").to_string() == "space round, repeat, repeat-y");
    js.eval("c.style.setProperty('mask-repeat','repeat,')");
    assert(js.eval("declared()").to_string() == "space round, repeat, repeat-y");
    js.eval("c.style.cssText='mask-repeat: round  round; mask-image: none, none'");
    assert(js.eval("declared()").to_string() == "round");
    assert(js.eval("computed()").to_string() == "round, round");
    js.eval("c.style.setProperty('mask-repeat','inherit')");
    assert(js.eval("computed()").to_string() == "space, round");
    js.eval("c.style.setProperty('mask-image','none, none, none')");
    assert(js.eval("computed()").to_string() == "space, round, space");
    js.eval("c.style.setProperty('mask-repeat','unset'); c.style.setProperty('mask-image','none')");
    assert(js.eval("computed()").to_string() == "repeat");
    js.eval("c.style.setProperty('mask-repeat','revert')");
    assert(js.eval("computed()").to_string() == "repeat");
    js.eval("c.style.removeProperty('mask-repeat')");
    assert(js.eval("computed()").to_string() == "repeat");
}
