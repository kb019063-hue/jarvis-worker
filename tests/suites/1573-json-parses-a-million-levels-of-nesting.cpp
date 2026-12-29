// Phase 1573, finding 1573: `JSON.parse` refused a deep document, and so did
// the private JSON reader behind `fetch().json()`, a `type: "json"` module and
// an import map.
//
// A JSON document nests as deeply as its text is long: Chromium 158.0.8127.0
// parses `[`x1,000,000 + `]`x1,000,000 in 145 ms. Both readers here recursed
// through the native stack and stopped at 30,000 — `JSON.parse` with a
// `RangeError`, the private one with a `SyntaxError`. They now keep the
// containers under construction in a vector of frames and run one loop, which
// is what the browser does; the reviver walk is still recursive, and both
// engines refuse it at the same few thousand levels (`RangeError`, 2,000 taken
// and 30,000 refused, measured on both).
//
// Measured against Chromium 158.0.8127.0 on 28 December 2026: the eighteen
// lines below are the same browser's, one per call. Phase 1596 adds eight
// more for the writer: `JSON.stringify` still walked the native stack on
// this suite's base and refused at 12,361 levels, where the readers it
// measures here take a million; a correct writer's text for these nests
// is fixed by construction, so its lengths are the browser's by the same
// arithmetic.
TEST(json_parses_a_million_levels_of_nesting) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><body><p>x</p></body>");
    page.js.eval(R"JS(
        // The browser's answers, in order.
        var expected = [
            "arr30000 ok 30000",
            "arr200000 ok 200000",
            "arr1000000 ok 1000000",
            "obj300000 ok object",
            "rev2000 ok 2000",
            "rev30000 throw RangeError",
            "dups {\"a\":22}",
            "proto true true",
            "empty {} []",
            "source \"a\" \"1\"",
            "source \"\" undefined",
            "bad \"\" SyntaxError",
            "bad \"[1,2\" SyntaxError",
            "bad \"{\\\"a\\\" 1}\" SyntaxError",
            "bad \"[1,]\" SyntaxError",
            "bad \"{\\\"a\\\":1,}\" SyntaxError",
            "bad \"nulll\" SyntaxError",
            "bad \"1 2\" SyntaxError",
            "str100000 ok 200001",
            "str1000000 ok 2000001",
            "strobj100000 ok 600001",
            "strreplfn ok 200001",
            "strreplarr ok 600001",
            "strspace2000 ok 4008001",
            "strcirc throw TypeError",
            "strrt ok 200000",
        ];
        var lines = [];
        function say(s) { lines.push(s); }
        function arrDeep(n) { return '['.repeat(n) + ']'.repeat(n); }
        function objDeep(n) { return '{"a":'.repeat(n) + '1' + '}'.repeat(n); }
        function arrayDepth(v) { var d = 0; while (Array.isArray(v)) { v = v[0]; d++; } return d; }
        function parseLine(name, text, reviver) {
            try {
                var v = reviver ? JSON.parse(text, function (k, x) { return x; }) : JSON.parse(text);
                say(name + ' ok ' + (Array.isArray(v) ? arrayDepth(v)
                        : (v && typeof v === 'object' ? 'object' : String(v))));
            } catch (e) {
                say(name + ' throw ' + (e && e.name));
            }
        }
        parseLine('arr30000', arrDeep(30000));
        parseLine('arr200000', arrDeep(200000));
        parseLine('arr1000000', arrDeep(1000000));
        parseLine('obj300000', objDeep(300000));
        parseLine('rev2000', arrDeep(2000), true);
        parseLine('rev30000', arrDeep(30000), true);
        say('dups ' + JSON.stringify(JSON.parse('{"a":1,"a":22}')));
        var proto = JSON.parse('{"__proto__":1}');
        say('proto ' + Object.prototype.hasOwnProperty.call(proto, '__proto__') + ' ' +
            (Object.getPrototypeOf(proto) === Object.prototype));
        say('empty ' + JSON.stringify(JSON.parse('{}')) + ' ' + JSON.stringify(JSON.parse('[]')));
        JSON.parse('{"a":1,"b":[2,"x"]}', function (k, v, ctx) {
            if (k === 'a' || k === 'x' || k === '') say('source ' + JSON.stringify(k) + ' ' + JSON.stringify(ctx.source));
            return v;
        });
        ['', '[1,2', '{"a" 1}', '[1,]', '{"a":1,}', 'nulll', '1 2'].forEach(function (t) {
            try { JSON.parse(t); say('bad ' + JSON.stringify(t) + ' ok'); }
            catch (e) { say('bad ' + JSON.stringify(t) + ' ' + e.name); }
        });
        function nestArr(n) { var v = 7; for (var i = 0; i < n; i++) v = [v]; return v; }
        function nestObj(n) { var v = 1; for (var i = 0; i < n; i++) v = {a: v}; return v; }
        function stringifyLine(name, value, replacer, space) {
            try { say(name + ' ok ' + JSON.stringify(value, replacer, space).length); }
            catch (e) { say(name + ' throw ' + (e && e.name)); }
        }
        stringifyLine('str100000', nestArr(100000));
        stringifyLine('str1000000', nestArr(1000000));
        stringifyLine('strobj100000', nestObj(100000));
        stringifyLine('strreplfn', nestArr(100000), function (k, v) { return v; });
        stringifyLine('strreplarr', nestObj(100000), ['a']);
        stringifyLine('strspace2000', nestArr(2000), null, 1);
        (function () {
            var root = []; var cur = root;
            for (var i = 0; i < 50000; i++) { var n = []; cur.push(n); cur = n; }
            cur.push(root);
            stringifyLine('strcirc', root);
        })();
        say('strrt ok ' + arrayDepth(JSON.parse(JSON.stringify(nestArr(200000)))));
        var failures = [];
        for (var i = 0; i < expected.length; i++) {
            if (lines[i] !== expected[i]) failures.push((i + 1) + ': ' + lines[i] + ' not ' + expected[i]);
        }
        if (lines.length !== expected.length) failures.push('lines ' + lines.length + ' not ' + expected.length);
        window.__failures = failures.join('; ');
        window.__checks = expected.length;
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
    assert(static_cast<int>(page.js.eval("window.__checks").to_number()) == 26);

    // The same reader through `fetch().json()`: a body of a million levels,
    // which used to stop at 20,000 with a SyntaxError, and one that is bad at
    // any depth still a SyntaxError.
    page.js.eval(R"JS(
        var deepAnswer = 'pending', badAnswer = 'pending';
        new Response('['.repeat(1000000) + ']'.repeat(1000000)).json().then(
            function () { deepAnswer = 'ok ' + 1000000; },
            function (e) { deepAnswer = 'throw ' + (e && e.name); });
        new Response('[1,2').json().then(
            function () { badAnswer = 'ok'; },
            function (e) { badAnswer = 'throw ' + (e && e.name); });
    )JS");
    const auto start = std::chrono::steady_clock::now();
    while ((page.js.eval("deepAnswer").to_string() == "pending" ||
            page.js.eval("badAnswer").to_string() == "pending") &&
           std::chrono::steady_clock::now() - start < std::chrono::seconds(60)) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    const std::string deep = page.js.eval("deepAnswer").to_string();
    const std::string bad = page.js.eval("badAnswer").to_string();
    if (deep != "ok 1000000" || bad != "throw SyntaxError") {
        std::fprintf(stderr, "      [1573] response.json(): deep %s, bad %s\n", deep.c_str(), bad.c_str());
    }
    assert(deep == "ok 1000000");
    assert(bad == "throw SyntaxError");
}
