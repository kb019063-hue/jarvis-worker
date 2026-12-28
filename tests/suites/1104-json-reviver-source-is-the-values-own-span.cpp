// Phase 1104, finding 1104: a reviver's source is a span, not a copy.
//
// With a callable reviver the parser used to build a `std::string` for every
// primitive it read, whether or not the reviver ever looked at
// `context.source`. It now records a `std::string_view` into the text it was
// given; the single string a reviver can see is still built in `internalize`,
// for every value that carries a source, immediately before the reviver is
// called. Nothing observable changes: the text is the value's own spelling,
// byte for byte. Every expectation below is Node v22.22.3's, and
// the suite is expected to pass on the old implementation too — it guards the
// result of the change, not its mechanism.

TEST(json_reviver_source_is_the_values_own_span) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // A number keeps the spelling it was written with, including the two
    // forms the double cannot hold: `1.0` keeps its point and `-0` its sign.
    assert(run("JSON.parse('1.0', (k, v, c) => c.source)") == "1.0");
    assert(run("JSON.parse('-0.0', (k, v, c) => c.source)") == "-0.0");
    assert(run("JSON.parse('1E+2', (k, v, c) => c.source)") == "1E+2");
    assert(run("JSON.parse('1e1000', (k, v, c) => c.source)") == "1e1000");

    // A string keeps its quotes and the escape it was written with, not the
    // character the escape means.
    assert(run("JSON.parse('\"\\\\u0041\"', (k, v, c) => c.source)") == "\"\\u0041\"");
    assert(run("JSON.parse('\"a\\\\/b\"', (k, v, c) => c.source)") == "\"a\\/b\"");
    assert(run("JSON.parse('\"a\\\\\\\"b\"', (k, v, c) => c.source)") == "\"a\\\"b\"");

    // The literals.
    assert(run("JSON.parse('true', (k, v, c) => c.source)") == "true");
    assert(run("JSON.parse('false', (k, v, c) => c.source)") == "false");
    assert(run("JSON.parse('null', (k, v, c) => c.source)") == "null");

    // The root is the trimmed text; a container has no `source` at all.
    assert(run("JSON.parse('  1  ', (k, v, c) => c.source)") == "1");
    assert(run("JSON.parse('  [1]  ', (k, v, c) => k === '' ? ('source' in c) : '')") == "false");
    assert(run("(function(){var s; JSON.parse('[1]', (k, v, c) => { if (k === '0') s = c.source; return v; }); return s;})()") == "1");

    // A nested primitive's span is its own, not the document's: each
    // element of the array keeps its own spelling, `-0` included.
    assert(run("(function(){var s = []; JSON.parse('{\"a\":[1, 1.5, -0]}', "
               "(k, v, c) => { if (k === '0' || k === '1' || k === '2') s.push(c.source); return v; }); "
               "return s.join('|');})()") == "1|1.5|-0");

    // A duplicate key's last writer is the one whose text the reviver sees.
    assert(run("(function(){var s; JSON.parse('{\"a\":1,\"a\":2.5}', (k, v, c) => { if (k === 'a') s = c.source; return v; }); return s;})()") == "2.5");

    // A value the reviver replaces forward keeps its own source; the
    // replacement itself has none, because the walk already answered it.
    assert(run("(function(){var s; JSON.parse('{\"a\":1}', (k, v, c) => "
               "{ if (k === 'a') { s = c.source; return 3; } return v; }); return s;})()") == "1");
}
