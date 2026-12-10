// Phase 989: computed values of four legacy WebKit properties.
TEST(computed_webkit_properties_resolve_initial_and_inheritance) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              ".parent { color: rgb(11, 22, 33); -webkit-text-fill-color: red; "
              "-webkit-box-orient: vertical; -webkit-line-clamp: 3; "
              "-webkit-tap-highlight-color: rgb(3, 4, 5); }"
              ".child { color: rgb(44, 55, 66); }"
              "</style></head><body><div class='parent' id='p'><span class='child' id='c'></span></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var p = document.getElementById('p'), c = document.getElementById('c');
        function computed(name) { return getComputedStyle(c).getPropertyValue(name); }
        function set(name, value) { c.style.setProperty(name, value); }
    )JS");
    // Fill and tap highlight inherit; box orientation and clamp do not.
    assert(js.eval("computed('-webkit-text-fill-color')").to_string() == "rgb(255, 0, 0)");
    assert(js.eval("computed('-webkit-tap-highlight-color')").to_string() == "rgb(3, 4, 5)");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "horizontal");
    assert(js.eval("computed('-webkit-line-clamp')").to_string() == "none");
    js.eval("set('-webkit-box-orient', 'inherit'); set('-webkit-line-clamp', 'inherit')");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "vertical");
    assert(js.eval("computed('-webkit-line-clamp')").to_string() == "3");
    js.eval("set('-webkit-box-orient', 'block-axis'); set('writing-mode', 'vertical-rl')");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "vertical");
    js.eval("set('-webkit-box-orient', 'inline-axis')");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "horizontal");
    js.eval("set('-webkit-text-fill-color', 'initial'); set('-webkit-tap-highlight-color', 'initial'); "
            "set('-webkit-box-orient', 'initial'); set('-webkit-line-clamp', 'initial')");
    assert(js.eval("computed('-webkit-text-fill-color')").to_string() == "rgb(44, 55, 66)");
    assert(js.eval("computed('-webkit-tap-highlight-color')").to_string() == "rgba(0, 0, 0, 0.18)");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "horizontal");
    assert(js.eval("computed('-webkit-line-clamp')").to_string() == "none");
    // Inherited currentcolor is resolved against the child, not the parent.
    js.eval("p.style.setProperty('-webkit-text-fill-color', 'currentcolor'); "
            "p.style.setProperty('-webkit-tap-highlight-color', 'currentcolor'); "
            "set('-webkit-text-fill-color', 'inherit'); set('-webkit-tap-highlight-color', 'inherit')");
    assert(js.eval("computed('-webkit-text-fill-color')").to_string() == "rgb(44, 55, 66)");
    assert(js.eval("computed('-webkit-tap-highlight-color')").to_string() == "rgb(44, 55, 66)");
    js.eval("p.style.color = 'rgb(0, 0, 200)'; c.style.color = 'rgb(0, 200, 0)'; "
            "p.style.setProperty('-webkit-text-fill-color', 'color-mix(in srgb, currentcolor 50%, red)'); "
            "p.style.setProperty('-webkit-tap-highlight-color', 'color-mix(in srgb, currentcolor 50%, red)')");
    assert(js.eval("computed('-webkit-text-fill-color')").to_string() == "color(srgb 0.5 0.392157 0)");
    assert(js.eval("computed('-webkit-tap-highlight-color')").to_string() == "color(srgb 0.5 0.392157 0)");
    js.eval("p.style.setProperty('-webkit-text-fill-color', 'currentcolor'); c.style.color = 'rgb(44, 55, 66)'");
    js.eval("set('-webkit-text-fill-color', 'unset'); set('-webkit-box-orient', 'unset'); "
            "set('-webkit-line-clamp', 'unset')");
    assert(js.eval("computed('-webkit-text-fill-color')").to_string() == "rgb(44, 55, 66)");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "horizontal");
    assert(js.eval("computed('-webkit-line-clamp')").to_string() == "none");
    // Reads of the declaration retain the authored axis keyword.
    js.eval("set('-webkit-box-orient', 'block-axis')");
    assert(js.eval("c.style.getPropertyValue('-webkit-box-orient')").to_string() == "block-axis");
    assert(js.eval("computed('-webkit-box-orient')").to_string() == "vertical");
    // An ancestor's revert inherits from its own parent for these properties.
    TestPage revert_page;
    revert_page.load("<!doctype html><html><body><div id='grand'><div id='parent'>"
                     "<span id='child'></span></div></div></body></html>");
    JsInterpreter& r = revert_page.js;
    r.eval("var g=document.getElementById('grand'), p=document.getElementById('parent'), "
           "c=document.getElementById('child'); "
           "g.style.setProperty('-webkit-text-fill-color', 'red'); "
           "g.style.setProperty('-webkit-tap-highlight-color', 'red'); "
           "p.style.setProperty('-webkit-text-fill-color', 'revert'); "
           "p.style.setProperty('-webkit-tap-highlight-color', 'revert-layer')");
    assert(r.eval("getComputedStyle(c).getPropertyValue('-webkit-text-fill-color')").to_string() == "rgb(255, 0, 0)");
    assert(r.eval("getComputedStyle(c).getPropertyValue('-webkit-tap-highlight-color')").to_string() == "rgb(255, 0, 0)");
}
