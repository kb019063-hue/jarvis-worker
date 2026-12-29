// Phase 1627, finding 1627: `Response.error()`, `Response.redirect(url, status)` and
// `Response.json(data, init)` (Fetch §5.5) answer what Chromium 158 answers. Until this phase the
// three were not functions of `Response`, and a call threw a TypeError. Every answer here is
// Chromium 158's, read on `.scratch-next/feat/` (combined.js and page.html of the phase, not
// committed) with absolute URLs only: a relative URL resolves against the page's base, which the
// probe's page did not have. The immutable headers of the first two throw on a change, and the
// headers of `Response.json` do not, as Chromium's do.
TEST(response_error_redirect_and_json_answer_what_the_browser_does) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load("<!doctype html><html><head><meta charset=\"utf-8\"></head><body></body></html>");
    JsInterpreter& js = page.js;
    const std::string answers = js.eval(R"JS(
        var out = [];
        function OUT(s) { out.push(s); }
function T(label, f) { try { OUT(label + ' ' + f()); } catch (e) { OUT(label + ' THREW ' + e.name); } }
T('error', function(){ var r = Response.error(); return typeof r + ' ' + r.type + ' ' + r.status + ' ' + r.ok + ' ' + r.statusText + ' ' + r.url + ' ' + r.bodyUsed; });
T('error body', function(){ return Response.error().body === null ? 'null' : 'stream'; });
T('error headers.set', function(){ Response.error().headers.set('a','b'); return 'ok'; });
T('error headers.delete', function(){ Response.error().headers.delete('a'); return 'ok'; });
T('redirect', function(){ var r = Response.redirect('https://example.test/a', 301); return r.status + ' ' + r.headers.get('location') + ' ' + r.type; });
T('redirect 303', function(){ return Response.redirect('https://example.test/', 303).status; });
T('redirect 307 location', function(){ return Response.redirect('https://example.test/a?b=1#f', 307).headers.get('Location'); });
T('redirect body', function(){ return Response.redirect('https://example.test/', 302).body === null ? 'null' : 'stream'; });
T('redirect url', function(){ return JSON.stringify(Response.redirect('https://example.test/').url); });
T('redirect ok', function(){ return Response.redirect('https://example.test/').ok; });
T('redirect headers.set', function(){ Response.redirect('https://example.test/', 301).headers.set('a','b'); return 'ok'; });
T('redirect 300', function(){ Response.redirect('https://example.test/', 300); return 'no'; });
T('redirect NaN', function(){ Response.redirect('https://example.test/', NaN); return 'no'; });
T('redirect bad url', function(){ Response.redirect('http://[bad'); return 'no'; });
T('redirect no args', function(){ Response.redirect(); return 'no'; });
T('json', function(){ var r = Response.json({a:1,b:[2]}); return r.status + ' ' + r.headers.get('content-type') + ' ' + r.type + ' ' + r.ok; });
T('json body', function(){ var r = Response.json({a:1}, {status:201, headers:{'x-t':'1'}}); return r.status + ' ' + r.headers.get('x-t') + ' ' + r.headers.get('content-type'); });
T('json keeps ct', function(){ return Response.json({}, {headers:{'Content-Type':'text/x'}}).headers.get('content-type'); });
T('json null', function(){ var r = Response.json(null); return r.status + ' ' + r.headers.get('content-type'); });
T('json ok', function(){ return Response.json({}, {status: 404}).ok; });
T('json statusText', function(){ return JSON.stringify(Response.json({}).statusText); });
T('json body stream', function(){ return Response.json({}).body === null ? 'null' : 'stream'; });
T('json text', function(){ return Response.json({a:[1,'x']}).bodyUsed; });
T('json headers.set', function(){ Response.json({}).headers.set('a','b'); return 'ok'; });
T('json undefined', function(){ Response.json(undefined); return 'no'; });
T('json function', function(){ Response.json(function(){}); return 'no'; });
T('json symbol', function(){ Response.json(Symbol('x')); return 'no'; });
T('json cyclic', function(){ var o={}; o.o=o; try { Response.json(o); } catch(e){ return e.name; } return 'none'; });
T('json no args', function(){ Response.json(); return 'no'; });

        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(error object error 0 false   false
error body null
error headers.set THREW TypeError
error headers.delete THREW TypeError
redirect 301 https://example.test/a default
redirect 303 303
redirect 307 location https://example.test/a?b=1#f
redirect body null
redirect url ""
redirect ok false
redirect headers.set THREW TypeError
redirect 300 THREW RangeError
redirect NaN THREW RangeError
redirect bad url THREW TypeError
redirect no args THREW TypeError
json 200 application/json default true
json body 201 1 application/json
json keeps ct text/x
json null 200 application/json
json ok false
json statusText ""
json body stream stream
json text false
json headers.set ok
json undefined THREW TypeError
json function THREW TypeError
json symbol THREW TypeError
json cyclic TypeError
json no args THREW TypeError)TXT";
    if (answers != expected) std::fprintf(stderr, "ANSWERS:\n%s\n--- expected:\n%s\n", answers.c_str(), expected.c_str());
    assert(answers == expected);
}
