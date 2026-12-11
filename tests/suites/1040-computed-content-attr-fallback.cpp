// Phase 1040: plain attr() string fallback in computed content.
TEST(computed_content_plain_attr_string_fallback) {
    using namespace litebird;
    TestPage page;
    page.load(R"HTML(<!doctype html><style>#x::before{content:"a" attr(title,"fallback") "b"}</style><div id="x" title="one" data-empty=""></div>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function value(v){x.style.setProperty('content',v); return getComputedStyle(x).content;}
        function decl(){return x.style.getPropertyValue('content');}
        function before(){return getComputedStyle(x,'::before').content;}
    )JS");
    assert(js.eval(R"JS(value('attr(title, "fallback")') === '"one"')JS").to_string() == "true");
    assert(js.eval(R"JS(decl() === 'attr(title, "fallback")')JS").to_string() == "true");
    assert(js.eval(R"JS(value('attr(missing, "fallback")') === '"fallback"')JS").to_string() == "true");
    assert(js.eval(R"JS(value('attr(data-empty, "fallback")') === '""')JS").to_string() == "true");
    assert(js.eval(R"JS(value('"a" attr(missing, "b" "c") "d"') === '"abcd"')JS").to_string() == "true");
    assert(js.eval(R"JS(value('attr(missing, "a,b)c")') === '"a,b)c"')JS").to_string() == "true");
    assert(js.eval(R"JS(value('attr(missing, "a\\22 b")') === '"a\\"b"')JS").to_string() == "true");
    assert(js.eval(R"JS(value('attr(missing, "")') === '""')JS").to_string() == "true");
    assert(js.eval(R"JS(value('attr(TITLE, "fallback")') === '"one"')JS").to_string() == "true");
    assert(js.eval(R"JS(before() === '"aoneb"')JS").to_string() == "true");
    js.eval("x.removeAttribute('title')");
    assert(js.eval(R"JS(before() === '"afallbackb"')JS").to_string() == "true");
    js.eval("x.setAttribute('title','two')");
    assert(js.eval(R"JS(before() === '"atwob"')JS").to_string() == "true");
    js.eval(R"JS(x.style.setProperty('content', 'attr(missing, 12px)'))JS");
    assert(js.eval(R"JS(decl() === 'attr(missing, 12px)')JS").to_string() == "true");
}
