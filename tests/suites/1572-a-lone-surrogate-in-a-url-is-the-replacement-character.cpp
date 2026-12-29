// Phase 1572: a lone surrogate in a URL is the replacement character.
TEST(a_lone_surrogate_in_a_url_is_the_replacement_character) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/dir/page.html");
    }));
    page.load(R"HTML(<!doctype html><html><body><a id="a"></a></body></html>)HTML");
    JsInterpreter& js = page.js;

    // The URL constructor takes a USVString, and its argument's unpaired
    // surrogate becomes U+FFFD before the parser sees it.
    assert(js.eval(R"JS(new URL('http://example.test/#\ud800').href === 'http://example.test/#%EF%BF%BD';)JS").to_string() == "true");
    // An attribute is a DOMString and may hold one; the URL parser is given
    // it as it stands, so this is the parser's own rule to keep.
    js.eval(R"JS(document.getElementById('a').href = 'http://example.test/asdf#\ud800';)JS");
    assert(js.eval(R"JS(document.getElementById('a').href === 'http://example.test/asdf#%EF%BF%BD';)JS").to_string() == "true");
    // The same in the path and in the query.
    js.eval(R"JS(document.getElementById('a').href = 'http://example.test/a\ud800b?q=\ud800';)JS");
    assert(js.eval(R"JS(document.getElementById('a').href === 'http://example.test/a%EF%BF%BDb?q=%EF%BF%BD';)JS").to_string() == "true");
    // A surrogate that is not alone is a character of its own and is left
    // alone: U+D83D U+DE00 is the emoji, and it is written as its UTF-8.
    assert(js.eval(R"JS(new URL('http://example.test/#\ud83d\ude00').href === 'http://example.test/#%F0%9F%98%80';)JS").to_string() == "true");
    // A percent-encoded lone surrogate is bytes, not a surrogate: it is left
    // as the percent-encoded bytes it is.
    assert(js.eval(R"JS(new URL('http://example.test/#%ED%A0%80').href === 'http://example.test/#%ED%A0%80';)JS").to_string() == "true");
}
