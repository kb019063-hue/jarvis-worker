// Phase 1760: a `content` `url()` decodes its CSS escapes, and an absolute
// address computes to the URL parser's serialization, percent-encoded — the
// answers Chromium 158.0.0 gives. Task 972, "Still open", the
// escaped/non-ASCII/whitespace URL clause.
TEST(content_urls_decode_escapes_and_encode_absolute_addresses) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document&) {}));
    page.load(R"HTML(<!doctype html><html><body><div id="x"></div></body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function read(v){x.style.setProperty('content',v);return getComputedStyle(x).content;}
        function declared(v){x.style.setProperty('content',v);return x.style.content;}
        function readAttr(v){x.setAttribute('style','content:'+v);return getComputedStyle(x).content;}
    )JS");
    // An unquoted url-token may escape a space, a parenthesis or a quote; the
    // escape is decoded, and the address is absolute, so it is the URL
    // parser's, with the space percent-encoded (`a%20b.png`).
    assert(js.eval(R"JS(read('url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a%20b.png\")");
    // A hex escape: `\28 ` is `(`, and the closing parenthesis of the function
    // follows it. Read through a `style` attribute, because the declaration's
    // own serialization of this one form differs (task 972, still open).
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
    // unencoded where the declaration is written (Chromium 158).
    assert(js.eval(R"JS(declared('url(https://a.test/a\\ b.png)'))JS").to_string() ==
           "url(\"https://a.test/a b.png\")");
    // Not this phase: Chromium 158 drops `content: url(https://a.test/a b.png)`,
    // whose url-token holds a raw space, and this engine keeps it. The
    // declaration grammar is a separate defect of task 972, and the answer
    // through a `style` attribute (`url(https://a.test/a b.png)`, unquoted,
    // against the browser's `normal`) goes with it.
}
