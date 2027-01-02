// Phase 1760: a `content` `url()` decodes its CSS escapes, and an absolute
// address computes to the URL parser's serialization, percent-encoded — the
// answers Chromium 158.0.0 gives. Task 972, "Still open", the
// escaped/non-ASCII/whitespace URL clause.
//
// Two of the rows are read through a `style` attribute rather than
// `style.setProperty`: since Phase 1752 the declaration door refuses a
// url-token that holds an escape (`url(https://a.test/a\ b.png)`), where
// Chromium 158 accepts it and the attribute door here does too. That is the
// declaration's grammar and a task of its own
// (`docs/tasks/1760-the-declaration-door-refuses-an-escaped-url-token.md`),
// not this phase; the computed answer is the same either way and is what is
// asserted here.
TEST(content_urls_decode_escapes_and_encode_absolute_addresses) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document&) {}));
    page.load(R"HTML(<!doctype html><html><body><div id="x"></div></body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function read(v){x.style.setProperty('content',v);return getComputedStyle(x).content;}
        function readAttr(v){x.setAttribute('style','content:'+v);return getComputedStyle(x).content;}
        function declAttr(v){x.setAttribute('style','content:'+v);return x.style.getPropertyValue('content');}
    )JS");
    // An unquoted url-token may escape a space or a parenthesis; the escape is
    // decoded, and the address is absolute, so it is the URL parser's, with the
    // space percent-encoded (`a%20b.png`) and the parenthesis kept.
    assert(js.eval(R"JS(readAttr('url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    // A hex escape: `\28 ` is `(`, and the closing parenthesis of the function
    // follows it.
    assert(js.eval(R"JS(readAttr('url(https://a.test/a\\28 b.png)'))JS").to_string() ==
           "url(\"https://a.test/a(b.png\")");
    // A quoted string keeps its escapes too: `\"` is a quote, and an absolute
    // address percent-encodes it (`a%22b.png`).
    assert(js.eval(R"JS(read('url("https://a.test/a\\"b.png")'))JS").to_string() ==
           "url(\"https://a.test/a%22b.png\")");
    // Non-ASCII is a byte sequence in the address: `%C3%A9` for `é`.
    assert(js.eval(R"JS(read('url("https://a.test/é.png")'))JS").to_string() ==
           "url(\"https://a.test/%C3%A9.png\")");
    // A relative address resolves against nothing here, so it stays its own
    // text — decoded, and quoted because `é` and `(` need quotes.
    assert(js.eval(R"JS(read('url(é.png)'))JS").to_string() == "url(\"é.png\")");
    assert(js.eval(R"JS(read('url("a\\(b.png")'))JS").to_string() == "url(\"a(b.png\")");
    // The controls: the four answers Chromium already gave before the change.
    assert(js.eval(R"JS(read('url("a b.png")'))JS").to_string() == "url(\"a b.png\")");
    assert(js.eval(R"JS(read('url("é.png")'))JS").to_string() == "url(\"é.png\")");
    assert(js.eval(R"JS(read('url(#frag)'))JS").to_string() == "url(\"#frag\")");
    assert(js.eval(R"JS(read('url(https://a.test/x.png)'))JS").to_string() ==
           "url(\"https://a.test/x.png\")");
    // The declared value is not the computed one: the browser keeps the space
    // unencoded where the declaration is written (Chromium 158), and the
    // declaration's own escapes are decoded there.
    assert(js.eval(R"JS(declAttr('url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a b.png\")");
    assert(js.eval(R"JS(declAttr('url(https://a.test/a\\28 b.png)'))JS").to_string() ==
           "url(\"https://a.test/a(b.png\")");
}
