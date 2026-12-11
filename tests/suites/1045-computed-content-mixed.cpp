// Phase 1045: adjacent content strings compute together around counters/quotes.
TEST(computed_content_mixed_string_counter_and_quote_runs) {
    using namespace litebird;
    TestPage page;
    page.load(R"HTML(<!doctype html><style>#x::before{content:"a" attr(title) counter(n) "b" "c"}</style><div id="x" title="T"></div>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(var x=document.getElementById('x');
        function read(v){ x.style.setProperty('content',v); return getComputedStyle(x).content; }
        function declared(){ return x.style.getPropertyValue('content'); }
        function before(){ return getComputedStyle(x,'::before').content; }
    )JS");
    assert(js.eval(R"JS(read('"a" "b" counter(n) "c" "d"') === '"ab" counter(n) "cd"')JS").to_string() == "true");
    assert(js.eval(R"JS(declared() === '"a" "b" counter(n) "c" "d"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('counter(n) "a" "b"') === 'counter(n) "ab"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" counter(n) "b"') === '"a" counter(n) "b"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" open-quote "b" "c" close-quote') === '"a" open-quote "bc" close-quote')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" counters(n, ") ") "b" "c"') === '"a" counters(n, ") ") "bc"')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a\\a " "b" counter(n)') === '"a\\a b" counter(n)')JS").to_string() == "true");
    assert(js.eval(R"JS(read('"a" attr(title) counter(n) attr(missing, "F") "b"') === '"aT" counter(n) "Fb"')JS").to_string() == "true");
    assert(js.eval(R"JS(before() === '"aT" counter(n) "bc"')JS").to_string() == "true");
    js.eval("x.setAttribute('title', 'U')");
    assert(js.eval(R"JS(before() === '"aU" counter(n) "bc"')JS").to_string() == "true");
    js.eval(R"JS(x.style.setProperty('content', '"a" "b" counter(n) / "alt"'))JS");
    assert(js.eval(R"JS(declared() === '"a" "b" counter(n) / "alt"')JS").to_string() == "true");
}
