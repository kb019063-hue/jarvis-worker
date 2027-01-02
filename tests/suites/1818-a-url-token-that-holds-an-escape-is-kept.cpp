// #1818: the `setProperty` door refused a url-token that holds a CSS escape,
// where Chromium 158.0.0 keeps it at every door (task 1760, measured there;
// re-measured on `6fe8e8b` for this suite). `StyleState::set_value` decoded
// escapes before its bad-url gate asked, so `url(a\ b.png)` became a url
// holding a literal space and `url(a\28 b.png)` one holding a literal `(`,
// and the gate refused both. The decode now stops at a url body, as the
// declaration-list door's and CssParser's already did.
TEST(setproperty_keeps_a_url_token_that_holds_an_escape) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document&) {}));
    page.load(R"HTML(<!doctype html><html><body><div id="x"></div><div id="y"></div><style id="sh"></style></body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function setDecl(p,v){x.style.cssText='';x.style.setProperty(p,v);return x.style.getPropertyValue(p);}
        function setComp(p,v){x.style.cssText='';x.style.setProperty(p,v);return getComputedStyle(x).getPropertyValue(p);}
        function textComp(p,v){x.style.cssText=p+':'+v;return getComputedStyle(x).getPropertyValue(p);}
        function attrComp(p,v){x.style.cssText='';x.setAttribute('style',p+':'+v);return getComputedStyle(x).getPropertyValue(p);}
    )JS");
    // The escaped space: declared with the space decoded and quoted, computed
    // through the URL parser (`a%20b.png`) — Chromium 158's answers at the
    // attribute door since Phase 1760, and now at `setProperty` too, for
    // `content` and for `background-image` alike.
    assert(js.eval(R"JS(setDecl('content','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a b.png\")");
    assert(js.eval(R"JS(setComp('content','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    assert(js.eval(R"JS(setDecl('background-image','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a b.png\")");
    assert(js.eval(R"JS(setComp('background-image','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    // The hex escape `\28 ` is `(`: content of the address, not its end.
    assert(js.eval(R"JS(setDecl('content','url(https://a.test/a\\28 b.png)'))JS").to_string() ==
           "url(\"https://a.test/a(b.png\")");
    assert(js.eval(R"JS(setComp('content','url(https://a.test/a\\28 b.png)'))JS").to_string() ==
           "url(\"https://a.test/a(b.png\")");
    assert(js.eval(R"JS(setComp('background-image','url(https://a.test/a\\28 b.png)'))JS").to_string() ==
           "url(\"https://a.test/a(b.png\")");
    // The direct setter is the same door: `style.content = ...` goes through
    // `set_value` as well.
    assert(js.eval(R"JS(x.style.cssText='';x.style.content='url(https://a.test/a\\ b.png)';getComputedStyle(x).content)JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    // The other doors keep answering as they did: a `cssText` write, the
    // attribute, and a stylesheet rule all hold the escaped url.
    assert(js.eval(R"JS(textComp('content','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    assert(js.eval(R"JS(attrComp('content','url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    assert(js.eval(R"JS(document.getElementById('sh').sheet.insertRule('#y{content:url(https://a.test/a\\ b.png)}',0);getComputedStyle(document.getElementById('y')).content)JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    // Phase 1752 stands: an *unescaped* parenthesis still ends the token, and
    // the declaration with it, at this door as at every other.
    assert(js.eval(R"JS(setDecl('content','url(a(b.png)'))JS").to_string().empty());
    assert(js.eval(R"JS(setComp('content','url(a(b.png)'))JS").to_string() == "normal");
    assert(js.eval(R"JS(setDecl('background-image','url(a(b.png)'))JS").to_string().empty());
    assert(js.eval(R"JS(setComp('background-image','url(a(b.png)'))JS").to_string() == "none");
    // A quoted url's escapes were never this defect, and still decode.
    assert(js.eval(R"JS(setComp('content','url("https://a.test/a\\"b.png")'))JS").to_string() ==
           "url(\"https://a.test/a%22b.png\")");
    // Escapes outside a url still decode, as Phase 944 settled: `\72 ed` is
    // the identifier `red`.
    assert(js.eval(R"JS(setDecl('color','\\72 ed'))JS").to_string() == "red");
    // And the feature door agrees, before and after: an escaped space is a
    // value Chromium 158 takes, an unescaped parenthesis is not.
    assert(js.eval(R"JS(CSS.supports('content','url(https://a.test/a\\ b.png)'))JS").to_string() == "true");
    assert(js.eval(R"JS(CSS.supports('content','url(a(b.png)'))JS").to_string() == "false");
}
