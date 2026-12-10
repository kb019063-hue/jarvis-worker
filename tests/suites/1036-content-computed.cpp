// Phase 1036: string and plain attr() computed content, on elements and pseudos.
TEST(computed_content_strings_and_attributes) {
    using namespace litebird;
    TestPage page;
    page.load(R"HTML(<!doctype html><style>#x::before {content: "a" attr(title) "b"}</style><div id="x" title="one"></div>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x = document.getElementById('x');
        function declared(v) { x.style.setProperty('content', v); return x.style.content; }
        function computed(v) { x.style.setProperty('content', v); return getComputedStyle(x).content; }
        function before() { return getComputedStyle(x, '::before').content; }
    )JS");
    assert(js.eval(R"JS(declared('"a" "b"') === '"a" "b"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('"a" "b"') === '"ab"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('"a" "" "b"') === '"ab"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('"a\\a " "b"') === '"a\\a b"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('attr(title)') === '"one"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('"a" attr(missing) "b"') === '"ab"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('attr(title) attr(title)') === '"oneone"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('none') === 'normal')JS").to_string() == "true");
    assert(js.eval(R"JS(before() === '"aoneb"')JS").to_string() == "true");
    js.eval(R"JS(x.setAttribute('title', 'two"\\three'))JS");
    assert(js.eval(R"JS(before() === '"atwo\\"\\\\threeb"')JS").to_string() == "true");
    js.eval(R"JS(x.setAttribute('title', 'a\u0000b'))JS");
    assert(js.eval(R"JS(computed('attr(title)') === '"a�b"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('"a" counter(n) "b"') === '"a" counter(n) "b"')JS").to_string() == "true");
    assert(js.eval(R"JS(computed('attr(title, "fallback")') === 'attr(title, "fallback")')JS").to_string() == "true");
}
