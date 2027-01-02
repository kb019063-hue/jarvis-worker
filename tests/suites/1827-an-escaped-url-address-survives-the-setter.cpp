// Phase 1827: a `url()` address keeps its CSS escapes at the setter, instead of
// being decoded into a space or a parenthesis and then refused as a bad url
// token. The answers are Chromium 158.0.0's, declared and computed.
TEST(an_escaped_url_address_survives_the_setter) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document&) {}));
    page.load(R"HTML(<!doctype html><html><head><style>#r{content:url(https://a.test/r\ s.png)}</style></head><body><div id="x"></div><div id="r"></div></body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function set(p,v){x.style.setProperty(p,v);return x.style.getPropertyValue(p);}
        function comp(p){return getComputedStyle(x).getPropertyValue(p);}
        function attr(p,v){x.setAttribute('style',p+':'+v);return x.style.getPropertyValue(p);}
    )JS");
    // An escaped space: the address keeps it, the declaration writes it quoted,
    // and the computed address percent-encodes it.
    assert(js.eval(R"JS(set('content','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a b.png\")");
    assert(js.eval(R"JS(comp('content'))JS").to_string() == "url(\"https://a.test/a%20b.png\")");
    // A hex escape that is a parenthesis: `\28 ` is `(`, and the address ends
    // at the url's own `)`.
    assert(js.eval(R"JS(set('content','url(https://a.test/a\\28 b.png)'))JS").to_string() ==
           "url(\"https://a.test/a(b.png\")");
    // The same token through another url property, and a list that holds it.
    assert(js.eval(R"JS(set('background-image','url(https://a.test/b\\ c.png)'))JS").to_string() ==
           "url(\"https://a.test/b c.png\")");
    assert(js.eval(R"JS(set('cursor','url(https://a.test/d\\ e.png), auto'))JS").to_string() ==
           "url(\"https://a.test/d e.png\"), auto");
    // The controls: an escaped dot is not a delimiter and was always accepted,
    // an escape outside a url is still decoded there, and a url holding a raw
    // space is still refused (Phase 1752's rule).
    assert(js.eval(R"JS(set('content','url(https://a.test/a\\.png)'))JS").to_string() ==
           "url(\"https://a.test/a.png\")");
    assert(js.eval(R"JS(set('color','\\72 ed'))JS").to_string() == "red");
    js.eval(R"JS(set('content','url(https://a.test/keep.png)'))JS");
    assert(js.eval(R"JS(set('content','url(https://a.test/a b.png)'))JS").to_string() ==
           "url(\"https://a.test/keep.png\")");
    // The style attribute and a rule keep the address too, as they did before
    // this phase; the setter was the one door that did not.
    assert(js.eval(R"JS(attr('content','url(https://a.test/f\\ g.png)'))JS").to_string() ==
           "url(\"https://a.test/f g.png\")");
    assert(js.eval(R"JS(getComputedStyle(document.getElementById('r')).content)JS").to_string() ==
           "url(\"https://a.test/r%20s.png\")");
}
