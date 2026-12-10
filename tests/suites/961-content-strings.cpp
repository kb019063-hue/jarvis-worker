// Phase 961: the string-only slice of content is decoded and serialized as CSS strings.
TEST(content_strings_are_cssom_serialized) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>p { content: 'x'; }</style></head>"
              "<body><p id='p'></p></body></html>");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var p = document.getElementById('p');
        function content_set(value) {
            p.style.cssText = '';
            p.style.setProperty('content', value);
            return p.style.getPropertyValue('content');
        }
        function content_attr(value) {
            p.setAttribute('style', 'content: ' + value);
            return p.style.getPropertyValue('content');
        }
    )JS");
    assert(js.eval(R"JS(content_set("'x'") === '"x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_attr("'x'") === '"x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set("''") === '""')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set("'a\"b'") === '"a\\"b"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"a\\\\b"') === '"a\\\\b"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"\\22 x"') === '"\\"x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"\\41 BC"') === '"ABC"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"\\1f600 x"') === '"😀x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"\\0 x"') === '"�x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"\\a x"') === '"\\a x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"\\7f x"') === '"\\7f x"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"ab\\\ncd"') === '"abcd"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set("'a''b'") === '"a" "b"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"unclosed') === '"unclosed"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('"unclosed\\') === '"unclosed"')JS").to_string() == "true");
    assert(js.eval(R"JS(content_set('var(--x, "Y")') === 'var(--x, "Y")')JS").to_string() == "true");
    js.eval("p.style.setProperty('--custom', \"'x'\")");
    assert(js.eval("p.style.getPropertyValue('--custom')").to_string() == "'x'");
    assert(js.eval("document.styleSheets[0].cssRules[0].style.getPropertyValue('content')").to_string() == "\"x\"");
}
