// Phase 970: transition's fifth longhand, single-layer shorthand and reset.
TEST(transition_behavior_is_a_shorthand_component) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>.sheet { transition: opacity 1s allow-discrete; }"
              ".direct { transition-behavior: allow-discrete; }</style></head>"
              "<body><div id='parent'><span id='target'></span></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var d = document.getElementById('target');
        var parent = document.getElementById('parent');
        function testTransition(x) { d.style.cssText = ''; d.style.setProperty('transition', x); }
        function b() { return d.style.getPropertyValue('transition-behavior'); }
        function c() { return getComputedStyle(d).getPropertyValue('transition-behavior'); }
    )JS");
    assert(js.eval("c()").to_string() == "normal");
    js.eval("testTransition('all 1s')");
    assert(js.eval("d.style.length").to_string() == "5");
    assert(js.eval("d.style.cssText").to_string() == "transition: 1s;");
    assert(js.eval("b()").to_string() == "normal");
    js.eval("testTransition('opacity 1s ease-in 2s allow-discrete')");
    assert(js.eval("d.style.cssText").to_string() == "transition: opacity 1s ease-in 2s allow-discrete;");
    assert(js.eval("b() + '/' + c()").to_string() == "allow-discrete/allow-discrete");
    js.eval("testTransition('allow-discrete normal')");
    assert(js.eval("d.style.getPropertyValue('transition-property')").to_string() == "normal");
    assert(js.eval("d.style.cssText").to_string() == "transition: normal allow-discrete;");
    js.eval("testTransition('normal allow-discrete')");
    assert(js.eval("d.style.getPropertyValue('transition-property')").to_string() == "allow-discrete");
    assert(js.eval("b()").to_string() == "normal");
    js.eval("testTransition('initial')");
    assert(js.eval("b() + '/' + c()").to_string() == "initial/normal");
    js.eval("testTransition('initial allow-discrete')");
    assert(js.eval("d.style.cssText").to_string().empty());
    js.eval("testTransition('allow-discrete 7px')");
    assert(js.eval("d.style.cssText").to_string().empty());
    js.eval("testTransition('steps(0) allow-discrete')");
    assert(js.eval("d.style.cssText").to_string().empty());
    js.eval("testTransition('cubic-bezier(2,0,0,1) 1s')");
    assert(js.eval("d.style.cssText").to_string().empty());
    js.eval("testTransition('ease -1s')");
    assert(js.eval("d.style.cssText").to_string() == "transition: -1s;");
    assert(js.eval("d.style.getPropertyValue('transition-delay')").to_string() == "-1s");
    js.eval("d.style.cssText = ''; d.style.setProperty('transition-behavior', 'allow-discrete, normal')");
    assert(js.eval("b() + '/' + c()").to_string() == "allow-discrete, normal/allow-discrete, normal");
    js.eval("d.style.setProperty('transition-behavior', 'invalid')");
    assert(js.eval("b()").to_string() == "allow-discrete, normal");
    js.eval("parent.style.setProperty('transition-behavior', 'allow-discrete'); d.style.setProperty('transition-behavior', 'inherit')");
    assert(js.eval("c()").to_string() == "allow-discrete");
    js.eval("d.style.cssText = ''; d.className = 'sheet'");
    assert(js.eval("c()").to_string() == "allow-discrete");
    js.eval("d.className = 'direct'");
    assert(js.eval("c()").to_string() == "allow-discrete");
}
