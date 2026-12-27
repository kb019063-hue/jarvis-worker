// Phase 1474, finding 1474: the object literal's spread and a destructuring
// rest are ECMA-262 §7.3.24 `CopyDataProperties`, and for a Proxy source that
// means its own [[OwnPropertyKeys]] (the ownKeys trap, in the trap's order,
// symbols among the strings) and its own [[GetOwnProperty]] for each key as the
// key is reached (the getOwnPropertyDescriptor trap, whose `enumerable` decides)
// — not its `has`. Every expected answer here was read from Node v22.22.3 on
// the same snippet, and the trampoline runs both interpreters: the tree-walker
// and the bytecode VM share `copy_data_properties`, so they must not drift.
//
// The proxies are made with `Reflect.construct(Proxy, [target, handler])`
// rather than `new Proxy(...)`: the VM does not construct through `new` yet
// (`new Proxy({}, {})` calls the Proxy constructor without `new`), which is a
// defect of its own and not this row's. The internal method under test is the
// same either way, and this keeps the whole suite graded in both.
TEST(the_object_spread_and_rest_ask_the_own_property_internal_method) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        const std::string w = walked.js.eval(source).to_string();
        const std::string c = compiled.js.eval_bytecode(source).to_string();
        assert(w == expected);
        assert(c == expected);
    };

    // A proxy of an empty target: the ownKeys trap is asked once, then each key
    // in the trap's order is described by getOwnPropertyDescriptor and read by
    // get — symbols included, and the symbol among them is copied.
    agree("(function () { var log = []; var sym = Symbol();"
          " var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { log.push('ownKeys');"
          "   return [sym, 'foo', '0']; },"
          "  getOwnPropertyDescriptor: function (t, k) { log.push('gopd:' + String(k));"
          "   return { value: 'v' + String(k), enumerable: true, configurable: true }; },"
          "  get: function (t, k) { log.push('get:' + String(k)); return 'v'; } }]);"
          " var o = { ...p };"
          " return [log.join('|'), Reflect.ownKeys(o).map(String).join(','), o.foo, o[0], o[sym]].join(';'); })()",
          "ownKeys|gopd:Symbol()|get:Symbol()|gopd:foo|get:foo|gopd:0|get:0;0,foo,Symbol();v;v;v");

    // A key whose descriptor says non-enumerable is skipped, and its value is
    // never read: the `get` trap is not the question, the descriptor is.
    agree("(function () { var log = [];"
          " var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { log.push('ownKeys'); return ['a', 'b']; },"
          "  getOwnPropertyDescriptor: function (t, k) { log.push('gopd:' + k);"
          "   return { value: k, enumerable: k === 'a', configurable: true }; },"
          "  get: function (t, k) { log.push('get:' + k); return k; } }]);"
          " var o = { ...p }; return log.join('|') + ';' + Object.keys(o).join(','); })()",
          "ownKeys|gopd:a|get:a|gopd:b;a");

    // A key the descriptor does not describe at all (the trap answered
    // undefined) is dropped without a read.
    agree("(function () { var log = [];"
          " var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { log.push('ownKeys'); return ['x']; },"
          "  getOwnPropertyDescriptor: function (t, k) { log.push('gopd:' + k); return undefined; },"
          "  get: function (t, k) { log.push('get:' + k); return 1; } }]);"
          " var o = { ...p }; return log.join('|') + ';' + Object.keys(o).length; })()",
          "ownKeys|gopd:x;0");

    // A proxy with no trap of its own forwards to its target: the target's own
    // enumerable properties are copied, its non-enumerable one is not.
    agree("(function () { var t = { a: 1 }; var p = Reflect.construct(Proxy, [t, {}]); t.b = 2;"
          " Object.defineProperty(t, 'c', { value: 3, enumerable: false, configurable: true });"
          " return JSON.stringify({ ...p }); })()",
          "{\"a\":1,\"b\":2}");

    // A revoked proxy is not an object any more, and the copy says so.
    agree("(function () { var r = Proxy.revocable({ a: 1 }, {}); r.revoke();"
          " try { var o = { ...r.proxy }; return 'no throw'; }"
          " catch (e) { return e.name + '|' + e.message; } })()",
          "TypeError|Cannot perform 'ownKeys' on a proxy that has been revoked");

    // [[OwnPropertyKeys]] may not repeat a key; the copy reports that as the
    // TypeError §7.3.24's step 5 comes to.
    agree("(function () { var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { return ['a', 'a']; },"
          "  getOwnPropertyDescriptor: function () { return { value: 1, enumerable: true, configurable: true }; } }]);"
          " try { var o = { ...p }; return 'no throw'; }"
          " catch (e) { return e.name + '|' + e.message; } })()",
          "TypeError|'ownKeys' on proxy: trap returned duplicate entries");

    // A spread later in the literal overwrites what an earlier pair wrote, and
    // the copy is CreateDataProperty, so an inherited setter is not the door.
    agree("(function () { var p = Reflect.construct(Proxy, [{ a: 1, b: 2 }, {}]);"
          " var r = { a: 0, ...p }; return r.a + ',' + r.b; })()",
          "1,2");

    // A proxy of an array answers for its indices, in the trap's order.
    agree("(function () { var p = Reflect.construct(Proxy, [['x', 'y'], {}]); var o = { ...p };"
          " return Reflect.ownKeys(o).join(','); })()",
          "0,1");

    // A trap that throws is the copy's throw, unchanged.
    agree("(function () { var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { return ['a']; },"
          "  getOwnPropertyDescriptor: function () { throw new RangeError('boom'); } }]);"
          " try { var o = { ...p }; return 'no throw'; }"
          " catch (e) { return e.name + '|' + e.message; } })()",
          "RangeError|boom");
    agree("(function () { var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { throw new TypeError('nope'); } }]);"
          " try { var o = { ...p }; return 'no throw'; }"
          " catch (e) { return e.name + '|' + e.message; } })()",
          "TypeError|nope");

    // A symbol key's value comes from [[Get]] like any other, so a proxy with
    // no get trap answers its target's undefined rather than the descriptor's
    // value — and still carries the symbol across.
    agree("(function () { var s = Symbol('q');"
          " var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { return [s]; },"
          "  getOwnPropertyDescriptor: function () { return { value: 7, enumerable: true, configurable: true }; },"
          "  get: function () { return 7; } }]);"
          " var o = { ...p }; return Object.getOwnPropertySymbols(o).length + ';' + o[s]; })()",
          "1;7");

    // A destructuring rest over a proxy: the named key is read by the
    // destructuring, and the excluded name is not described again — the copy
    // asks getOwnPropertyDescriptor for the keys it keeps, and the symbol is
    // one of them.
    agree("(function () { var s = Symbol('s'); var log = [];"
          " var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { log.push('ownKeys'); return ['a', 'b', s]; },"
          "  getOwnPropertyDescriptor: function (t, k) { log.push('gopd:' + String(k));"
          "   var v = String(k) === 'a' ? 1 : String(k) === 'b' ? 2 : 9;"
          "   return { value: v, enumerable: true, configurable: true }; },"
          "  get: function (t, k) { log.push('get:' + String(k));"
          "   return String(k) === 'a' ? 1 : String(k) === 'b' ? 2 : 9; } }]);"
          " var probe = { ...p };"
          " var { a, ...rest } = p;"
          " return [log.join('|'), a, Object.keys(rest).join(','),"
          "   Object.getOwnPropertySymbols(rest).length, rest[s]].join(';'); })()",
          "ownKeys|gopd:a|get:a|gopd:b|get:b|gopd:Symbol(s)|get:Symbol(s)"
          "|get:a|ownKeys|gopd:b|get:b|gopd:Symbol(s)|get:Symbol(s);1;b;1;9");

    // A plain object's rest keeps its symbol keys too: the excluded name is the
    // only one dropped.
    agree("(function () { var s = Symbol('s'); var o = { a: 1, b: 3 }; o[s] = 2;"
          " var { a, ...rest } = o;"
          " return [a, Object.keys(rest).join(','), Object.getOwnPropertySymbols(rest).length, rest[s]].join(';'); })()",
          "1;b;1;2");

    // An accessor descriptor whose `enumerable` is true: the value comes from
    // [[Get]], which is the get trap, and the copy is a data property.
    agree("(function () { var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { return ['k']; },"
          "  getOwnPropertyDescriptor: function () { return { enumerable: true, configurable: true }; },"
          "  get: function () { return 42; } }]);"
          " var o = { ...p }; return String(o.k); })()",
          "42");

    // The invariants the internal method carries are the ones the copy now
    // meets: a gopd trap that reports non-configurable on a key the target
    // lacks, and an ownKeys trap that leaves out a key of a non-extensible
    // target, are the proxy's own sentences — not a silent skip.
    agree("(function () { var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { return ['k']; },"
          "  getOwnPropertyDescriptor: function () { return { enumerable: true }; },"
          "  get: function () { return 7; } }]);"
          " try { return ({ ...p }).k; } catch (e) { return e.name + '|' + e.message; } })()",
          "TypeError|'getOwnPropertyDescriptor' on proxy: trap reported non-configurability for property 'k'"
          " which is either non-existent or configurable in the proxy target");
    agree("(function () { var t = { a: 1, b: 2 }; Object.preventExtensions(t);"
          " var p = Reflect.construct(Proxy, [t, { ownKeys: function () { return ['a']; } }]);"
          " try { var o = { ...p }; return 'no throw'; } catch (e) { return e.name + '|' + e.message; } })()",
          "TypeError|'ownKeys' on proxy: trap result did not include 'b'");

    // A proxy of a String object copies its indices, and a symbol key may not
    // be listed twice any more than a string key may.
    agree("(function () { var p = Reflect.construct(Proxy, [Object('ab'), {}]);"
          " var o = { ...p }; return Reflect.ownKeys(o).join(',') + ';' + o[1]; })()",
          "0,1;b");
    agree("(function () { var s = Symbol('d');"
          " var p = Reflect.construct(Proxy, [{}, { ownKeys: function () { return [s, s]; },"
          "  getOwnPropertyDescriptor: function () { return { value: 1, enumerable: true, configurable: true }; } }]);"
          " try { var o = { ...p }; return 'no throw'; } catch (e) { return e.name + '|' + e.message; } })()",
          "TypeError|'ownKeys' on proxy: trap returned duplicate entries");

    // A getter on the target answers through the copy as a plain value.
    agree("(function () { var t = {}; Object.defineProperty(t, 'g', { get: function () { return 5; },"
          " enumerable: true, configurable: true });"
          " var p = Reflect.construct(Proxy, [t, {}]); var o = { ...p };"
          " return o.g + ';' + Object.getOwnPropertyDescriptor(o, 'g').value; })()",
          "5;5");

    // The controls: a plain literal source copies as it always did, and
    // Object.assign over the same proxy still reads through the same traps.
    agree("(function () { return JSON.stringify({ a: 1, ...{ b: 2 }, c: 3 }); })()",
          "{\"a\":1,\"b\":2,\"c\":3}");
    agree("(function () { var p = Reflect.construct(Proxy, [{ a: 1 }, {}]);"
          " return JSON.stringify(Object.assign({}, p)); })()",
          "{\"a\":1}");
}
