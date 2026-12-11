// Phase 1056: plain computed content URLs split adjacent string/attr runs.
TEST(computed_content_strings_around_plain_urls) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/dir/page.html");
    }));
    page.load(R"HTML(<!doctype html><html><head><base href="https://example.test/dir/page.html"><style>#x::before{content:"a" attr(title) url(img.png) "b" "c"}</style></head><body><div id="x" title="T"></div></body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function read(v){x.style.setProperty('content',v);return getComputedStyle(x).content;}
        function before(){return getComputedStyle(x,'::before').content;}
        function declared(){return x.style.getPropertyValue('content');}
    )JS");
    assert(js.eval(R"JS(read('url(img.png)') === 'url("https://example.test/dir/img.png")')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" "b" url(img.png) "c" "d"') === '"ab" url("https://example.test/dir/img.png") "cd"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('attr(title) url(img.png) attr(missing, "F")') === '"T" url("https://example.test/dir/img.png") "F"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" counter(n) url(#icon) "b"') === '"a" counter(n) url("#icon") "b"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"url(a.png)" url("")') === '"url(a.png)" url("")')JS").to_string() == "true");
    assert(js.eval(R"JS(read('url(https://example.test/a.png) "x"') === 'url("https://example.test/a.png") "x"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" url("x)y.png") "b"') === '"a" url("https://example.test/dir/x)y.png") "b"')JS").to_string() == "true");
    assert(js.eval(R"JS(before() === '"aT" url("https://example.test/dir/img.png") "bc"')JS").to_string() == "true");
    js.eval("x.setAttribute('title','new')");
    assert(js.eval(R"JS(before() === '"anew" url("https://example.test/dir/img.png") "bc"')JS").to_string() == "true");
    js.eval(R"JS(x.style.setProperty('content','"a" url(img.png) / "alt"'))JS");
    assert(js.eval(R"JS(declared() === '"a" url("img.png") / "alt"')JS").to_string() == "true");
}
