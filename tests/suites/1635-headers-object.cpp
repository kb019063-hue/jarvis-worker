// Phase 1635, finding 1635: the Headers object, by the tests browsers share.
//
// `tests/wpt/fetch/api/headers` is the oracle for this object at the standard's
// own level (the phase vendored its 14 files; `make wpt` runs them). This suite
// holds what Node v22.22.3 (undici, which passes the same tests) answers for the
// shapes the family turns on, answered back here:
//
//   * the list, not a map: `set-cookie` keeps one entry per value, iteration
//     sees them apart and `get` joins them;
//   * the iterator's counter over a sort-and-combine recomputed every step --
//     the four mutation rows are the shapes headers-basic.any.js asks for, and
//     the row that walks `baz` twice is not a defect;
//   * its prototype: `next` enumerable, writable and configurable, the object
//     itself iterable, the prototype's own %IteratorPrototype%;
//   * the Web IDL conversions: `null` and `1` are not a HeadersInit, a code
//     unit above 0xFF is not a ByteString, a pair is exactly two long, and a
//     value is trimmed before it is checked ("\rtrace" normalises to "trace",
//     which is then a forbidden method rather than an invalid value);
//   * bytes both ways: a form feed and a U+00A0 inside a value survive the round
//     trip, which is what a UTF-8 assumption broke.
//
// Two rows are the engine's words and not Node's: the refusals of a value with
// a NUL say "Failed to execute 'append' on 'Headers': Invalid header value."
// where Node says `Headers.append: "bc" is an invalid header value.` The class
// (`TypeError`) and the refusal are the same; only the sentence differs.
//
// The guards are *not* here: undici applies none (a Request's headers keep
// `cookie` and `x-http-method-override: trace`, a Response's keep `set-cookie`),
// where the standard and the vendored tests require the Request to drop them and
// the Response to refuse `set-cookie`. `tests/wpt/fetch/api/headers` is the
// oracle for those rows, and the engine answers it.
TEST(headers_object_list_iteration_and_conversions) {
    struct Case {
        const char* name;
        const char* expected;
    };
    static const Case kCases[] = {
        {"empty", ""},
        {"record-order", "a=1|b=2|c=3"},
        {"record-lowercases-and-trims", "x-bar=b|x-foo=a"},
        {"append-combines", "a=1, 2 get=1, 2"},
        {"set-replaces", "a=3"},
        {"delete", "b=2"},
        {"set-cookie-list", "b=3|set-cookie=x=1|set-cookie=y=2 get=x=1, y=2 cookies=[\"x=1\",\"y=2\"]"},
        {"get-missing", "null"},
        {"has", "true,false"},
        {"iteration-removed-before", "bar,baz"},
        {"iteration-removed-after", "bar,baz,quux"},
        {"iteration-appended", "bar,baz,foo,quux,x-yz"},
        {"iteration-prepended", "bar=0,baz=1,baz=1,foo=2,quux=3"},
        {"iterator-shape", "[object Headers Iterator] next=function enumerable=true writable=true configurable=true selfIterable=true top=[object Iterator]"},
        {"forEach", "a=1,b=2"},
        {"keys-values-entries", "[\"a\",\"b\"][\"1\",\"2\"][[\"a\",\"1\"],[\"b\",\"2\"]]"},
        {"construct-from-headers", "a=1, 2"},
        {"construct-from-custom-iterator", "test=test"},
        {"construct-from-array-of-pairs", "a=1|b=2"},
        {"null-init", "threw TypeError: Headers constructor: Argument 1 could not be converted to one of: sequence<sequence<ByteString>>, record<ByteString, ByteString>."},
        {"number-init", "threw TypeError: Headers constructor: Argument 1 could not be converted to one of: sequence<sequence<ByteString>>, record<ByteString, ByteString>."},
        {"bad-name", "threw TypeError: Cannot convert argument to a ByteString because the character at index 7 has a value of 256 which is greater than 255."},
        {"bad-value-bytestring", "threw TypeError: Cannot convert argument to a ByteString because the character at index 12 has a value of 256 which is greater than 255."},
        {"nul-value", "threw TypeError: Failed to execute 'Headers' on 'Headers': Invalid header value."},
        {"short-pair", "threw TypeError: Headers constructor: expected name/value pair to be length 2, found 1."},
        {"long-pair", "threw TypeError: Headers constructor: expected name/value pair to be length 2, found 3."},
        {"nul-value-append", "threw TypeError: Failed to execute 'append' on 'Headers': Invalid header value."},
        {"cr-value-normalises", "appended"},
        {"form-feed-kept", "\"\\f\\ttab\""},
        {"nbsp-round-trip", "\"newLine\302\240\""},
        {"guard-none-allows-set-cookie", "[\"foo=bar\"]"},
    };
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
// Node's answers for the Headers object, which tests/suites/1635 records.
var results = [];
function OUT(line) { results.push(String(line)); }
function run(name, f) {
  try { OUT(name + '\t' + f()); } catch (e) { OUT(name + '\tthrew ' + e.name + ': ' + e.message); }
}
function show(h) { var out = []; for (const [k, v] of h) out.push(k + '=' + v); return out.join('|'); }

run('empty', () => show(new Headers()));
run('record-order', () => show(new Headers({b: '2', a: '1', c: '3'})));
run('record-lowercases-and-trims', () => show(new Headers({'X-Foo': '  a\t', 'x-bar': '\r\nb\n'})));
run('append-combines', () => { const h = new Headers(); h.append('a', '1'); h.append('A', '2'); return show(h) + ' get=' + h.get('a'); });
run('set-replaces', () => { const h = new Headers(); h.append('a', '1'); h.append('a', '2'); h.set('a', '3'); return show(h); });
run('delete', () => { const h = new Headers({a: '1', b: '2'}); h.delete('A'); return show(h); });
run('set-cookie-list', () => { const h = new Headers(); h.append('set-cookie', 'x=1'); h.append('Set-Cookie', 'y=2'); h.append('b', '3'); return show(h) + ' get=' + h.get('set-cookie') + ' cookies=' + JSON.stringify(h.getSetCookie()); });
run('get-missing', () => JSON.stringify(new Headers().get('nope')));
run('has', () => new Headers({a: '1'}).has('A') + ',' + new Headers().has('a'));
run('iteration-removed-before', () => { const h = new Headers({foo: '2', baz: '1', BAR: '0'}); const k = []; for (const [n] of h) { k.push(n); h.delete('foo'); } return k.join(','); });
run('iteration-removed-after', () => { const h = new Headers({foo: '2', baz: '1', BAR: '0', quux: '3'}); const k = []; for (const [n] of h) { k.push(n); if (n === 'baz') h.delete('bar'); } return k.join(','); });
run('iteration-appended', () => { const h = new Headers({foo: '2', baz: '1', BAR: '0', quux: '3'}); const k = []; for (const [n] of h) { k.push(n); if (n === 'baz') h.append('X-yZ', '4'); } return k.join(','); });
run('iteration-prepended', () => { const h = new Headers({foo: '2', baz: '1', BAR: '0', quux: '3'}); const k = []; for (const [n, v] of h) { k.push(n + '=' + v); if (n === 'baz') h.append('abc', '-1'); } return k.join(','); });
run('iterator-shape', () => { const it = new Headers({a: '1'}).keys(); const proto = Object.getPrototypeOf(it); const d = Object.getOwnPropertyDescriptor(proto, 'next'); return Object.prototype.toString.call(it) + ' next=' + typeof it.next + ' enumerable=' + d.enumerable + ' writable=' + d.writable + ' configurable=' + d.configurable + ' selfIterable=' + (it[Symbol.iterator]() === it) + ' top=' + Object.prototype.toString.call(Object.getPrototypeOf(proto)); });
run('forEach', () => { const h = new Headers({b: '2', a: '1'}); const seen = []; h.forEach(function (v, k, c) { seen.push(k + '=' + v + (c === h ? '' : '!')); }); return seen.join(','); });
run('keys-values-entries', () => { const h = new Headers({b: '2', a: '1'}); return JSON.stringify([...h.keys()]) + JSON.stringify([...h.values()]) + JSON.stringify([...h.entries()]); });
run('construct-from-headers', () => { const h = new Headers({a: '1'}); h.append('a', '2'); const copy = new Headers(h); h.set('b', '3'); return show(copy); });
run('construct-from-custom-iterator', () => { const h = new Headers(); h[Symbol.iterator] = function* () { yield ['test', 'test']; }; return show(new Headers(h)); });
run('construct-from-array-of-pairs', () => show(new Headers([['b', '2'], ['a', '1']])));
run('null-init', () => new Headers(null));
run('number-init', () => new Headers(1));
run('bad-name', () => new Headers([['invalid\u0100', 'v']]));
run('bad-value-bytestring', () => new Headers([['name', 'invalidValue\u0100']]));
run('nul-value', () => new Headers({name: 'a\u0000b'}));
run('short-pair', () => new Headers([['name']]));
run('long-pair', () => new Headers([['n', 'v', 'x']]));
run('nul-value-append', () => new Headers().append('a', 'b\u0000c'));
run('cr-value-normalises', () => { const h = new Headers(); h.append('x-http-method-override', '\rtrace'); return 'appended'; });
run('form-feed-kept', () => { const h = new Headers(); h.append('name7', '\t\f\ttab\n'); return JSON.stringify(h.get('name7')); });
run('nbsp-round-trip', () => { const h = new Headers(); h.append('name8', 'newLine\u00a0'); return JSON.stringify(h.get('name8')); });
run('guard-none-allows-set-cookie', () => { const h = new Headers(); h.append('set-cookie', 'foo=bar'); return JSON.stringify(h.getSetCookie()); });

)JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(30));
    const std::string got = js.eval("results.join('\\n')").to_string();
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= got.size()) {
        const std::size_t end = got.find('\n', start);
        lines.push_back(got.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    assert(lines.size() == sizeof(kCases) / sizeof(kCases[0]));
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string want = std::string(kCases[i].name) + "\t" + kCases[i].expected;
        if (lines[i] != want) {
            std::fprintf(stderr, "case %zu %s\n  want [%s]\n  got  [%s]\n", i, kCases[i].name,
                         want.c_str(), lines[i].c_str());
        }
        assert(lines[i] == want);
    }
}
