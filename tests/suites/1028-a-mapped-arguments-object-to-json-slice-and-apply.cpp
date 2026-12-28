// A mapped `arguments` object is not an array to `JSON.stringify`, and
// `Array.prototype` methods and `apply` read and write its live places.
//
// Phase 1028, finding 1028: `make_arguments_object` constructs `arguments` with
// `make_array` (`is_array = true`), leaving `Array.prototype` fast paths,
// `JSON.stringify`, and `array_like_to_vector` (`Function.prototype.apply`,
// `Reflect.apply`, `Reflect.construct`) reading the initial `array_elements`
// snapshot or treating `arguments` as a JSON array instead of an ordinary
// object whose mapped indices live in `MappedArguments`.
//
// Every expected string below matches Chromium 158 and Node v22.22.3.
TEST(a_mapped_arguments_object_to_json_slice_and_apply) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto value = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- JSON.stringify(arguments) writes an object, not an array ----------
    assert(value("(function (a, b, c) { return JSON.stringify(arguments); })(1, 2, 3)") ==
           "{\"0\":1,\"1\":2,\"2\":3}");
    assert(value("(function (a, b, c) { a = 9; b = 8; return JSON.stringify(arguments); })(1, 2, 3)") ==
           "{\"0\":9,\"1\":8,\"2\":3}");
    assert(value("(function (a, b, c) { 'use strict'; a = 9; return JSON.stringify(arguments); })(1, 2, 3)") ==
           "{\"0\":1,\"1\":2,\"2\":3}");
    assert(value("(function (a, ...rest) { a = 9; return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":1,\"1\":2}");
    assert(value("(function (a, b = 2) { a = 9; return JSON.stringify(arguments); })(1)") ==
           "{\"0\":1}");
    assert(value("(function (a, a) { a = 9; return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":1,\"1\":9}");
    assert(value("(function (a, b) { a = 9; return JSON.stringify({ args: arguments, arr: [arguments] }); })(1, 2)") ==
           "{\"args\":{\"0\":9,\"1\":2},\"arr\":[{\"0\":9,\"1\":2}]}");

    // Undefined / function values are omitted (not serialized as null), extra
    // own properties participate, and deleted or non-enumerable indices do not.
    assert(value("(function (a, b, c) { return JSON.stringify(arguments); })(1, undefined, function () {})") ==
           "{\"0\":1}");
    assert(value("(function (a, b) { a = 9; arguments.foo = 'x'; arguments[5] = 55; "
                 "return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":9,\"1\":2,\"5\":55,\"foo\":\"x\"}");
    assert(value("(function (a, b, c) { delete arguments[0]; a = 5; return JSON.stringify(arguments); })(1, 2, 3)") ==
           "{\"1\":2,\"2\":3}");
    assert(value("(function (a, b, c) { a = 9; Object.defineProperty(arguments, '0', { enumerable: false }); "
                 "return JSON.stringify(arguments); })(1, 2, 3)") ==
           "{\"1\":2,\"2\":3}");
    assert(value("(function (a, b) { Object.defineProperty(arguments, '0', { value: 3 }); a = 4; "
                 "return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":4,\"1\":2}");
    assert(value("(function (a, b) { Object.defineProperty(arguments, '0', { value: 3, writable: false }); a = 4; "
                 "return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":3,\"1\":2}");
    assert(value("(function (a, b) { Object.defineProperty(arguments, '0', { get: function () { return 'g'; }, "
                 "enumerable: true, configurable: true }); return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":\"g\",\"1\":2}");
    assert(value("(function (a, b) { Object.freeze(arguments); a = 9; return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":1,\"1\":2}");
    assert(value("(function (a, b) { a = 9; Object.setPrototypeOf(arguments, Array.prototype); "
                 "return JSON.stringify(arguments); })(1, 2)") ==
           "{\"0\":9,\"1\":2}");

    // Replacer interactions: an arguments object is not an IsArray replacer,
    // while an array allow-list or function replacer reads mapped values.
    assert(value("(function (a) { return JSON.stringify({ 0: 1, a: 2, x: 3 }, arguments); })('a')") ==
           "{\"0\":1,\"a\":2,\"x\":3}");
    assert(value("(function (a, b) { a = 9; return JSON.stringify(arguments, ['0', 'length']); })(1, 2)") ==
           "{\"0\":9,\"length\":2}");
    assert(value("(function (a, b) { a = 9; return JSON.stringify(arguments, function (k, v) { "
                 "return k === '0' ? v * 10 : v; }); })(1, 2)") ==
           "{\"0\":90,\"1\":2}");
    assert(value("(function (a) { a = 9; arguments.toJSON = function () { return { z: this[0] }; }; "
                 "return JSON.stringify(arguments); })(1)") ==
           "{\"z\":9}");

    // ---- Array.prototype.slice and siblings read and write live bindings ---
    assert(value("(function (a, b, c) { a = 9; return Array.prototype.slice.call(arguments).join(','); })(1, 2, 3)") ==
           "9,2,3");
    assert(value("(function (a, a) { a = 9; return Array.prototype.slice.call(arguments).join(','); })(1, 2)") ==
           "1,9");
    assert(value("(function (a, b, c) { a = 9; return Array.prototype.slice.call(arguments, -2).join(','); })(1, 2, 3)") ==
           "2,3");
    assert(value("(function (a, b, c) { delete arguments[1]; a = 9; var s = Array.prototype.slice.call(arguments); "
                 "return [0 in s, 1 in s, 2 in s, s[0], s[2]].join(','); })(1, 2, 3)") ==
           "true,false,true,9,3");
    assert(value("(function (a, b) { 'use strict'; a = 9; return Array.prototype.slice.call(arguments).join(','); })(1, 2)") ==
           "1,2");
    assert(value("(function (a, b) { Object.freeze(arguments); a = 9; "
                 "return Array.prototype.slice.call(arguments).join(','); })(1, 2)") ==
           "1,2");

    // Other Array.prototype readers and mutators bypass dense element snapshots too.
    assert(value("(function (a, b) { a = 9; return [Array.prototype.includes.call(arguments, 9), "
                 "Array.prototype.includes.call(arguments, 1)].join(','); })(1, 2)") ==
           "true,false");
    assert(value("(function (a, b) { a = 9; return [Array.prototype.toReversed.call(arguments).join(','), "
                 "Array.prototype.toSorted.call(arguments, function (x, y) { return x - y; }).join(','), "
                 "Array.prototype.with.call(arguments, 1, 8).join(',')].join('|'); })(1, 2)") ==
           "2,9|2,9|9,8");
    assert(value("(function (a, b, c) { a = 9; return Array.prototype.toSpliced.call(arguments, 1, 1, 8).join(','); })(1, 2, 3)") ==
           "9,8,3");
    assert(value("(function (a, b, c) { a = 9; Array.prototype.reverse.call(arguments); "
                 "return [a, b, c, arguments[0], arguments[2]].join(','); })(1, 2, 3)") ==
           "3,2,9,3,9");
    assert(value("(function (a, b, c) { a = 9; Array.prototype.sort.call(arguments, function (x, y) { return x - y; }); "
                 "return [a, b, c, arguments[0], arguments[1], arguments[2]].join(','); })(1, 2, 3)") ==
           "2,3,9,2,3,9");
    assert(value("(function (a, b) { Array.prototype.fill.call(arguments, 7); "
                 "return [a, b, arguments[0], arguments[1]].join(','); })(1, 2)") ==
           "7,7,7,7");
    assert(value("(function (a, b, c) { a = 9; Array.prototype.copyWithin.call(arguments, 1, 0, 1); "
                 "return [a, b, c, arguments[0], arguments[1]].join(','); })(1, 2, 3)") ==
           "9,9,3,9,9");
    assert(value("(function (a, b, c) { a = 9; var r = Array.prototype.splice.call(arguments, 0, 2, 7); "
                 "return [a, b, c, arguments[0], arguments[1], arguments.length, r.join(',')].join('/'); })(1, 2, 3)") ==
           "7/3/3/7/3/2/9,2");
    assert(value("(function (a, b) { b = 9; var x = Array.prototype.pop.call(arguments); "
                 "return [x, a, b, arguments.length, 1 in arguments].join(','); })(1, 2)") ==
           "9,1,9,1,false");
    assert(value("(function (a, b) { a = 9; b = 8; var x = Array.prototype.shift.call(arguments); "
                 "return [x, a, b, arguments.length, arguments[0], 1 in arguments].join(','); })(1, 2)") ==
           "9,8,8,1,8,false");
    assert(value("(function (a, b) { a = 9; Array.prototype.unshift.call(arguments, 7); "
                 "return [a, b, arguments.length, arguments[0], arguments[1], arguments[2]].join(','); })(1, 2)") ==
           "7,9,3,7,9,2");

    // ---- Function.prototype.apply, Reflect.apply, Reflect.construct --------
    assert(value("(function (a, b, c) { a = 9; return (function () { "
                 "return [arguments[0], arguments[1], arguments[2]].join(','); }).apply(null, arguments); })(1, 2, 3)") ==
           "9,2,3");
    assert(value("(function (a, b, c) { a = 9; delete arguments[1]; return (function (x, y, z) { "
                 "return [x, typeof y, z, arguments.length].join(','); }).apply(null, arguments); })(1, 2, 3)") ==
           "9,undefined,3,3");
    assert(value("(function (a, b) { Object.defineProperty(arguments, '0', { get: function () { return 'g'; }, "
                 "configurable: true }); return (function (x, y) { return x + ':' + y; }).apply(null, arguments); })(1, 2)") ==
           "g:2");
    assert(value("(function (a, b, c) { a = 9; return Reflect.apply(function (x, y, z) { "
                 "return [x, y, z].join(','); }, null, arguments); })(1, 2, 3)") ==
           "9,2,3");
    assert(value("(function (a, b) { a = 9; function Box(x, y) { this.v = x + ':' + y; } "
                 "return Reflect.construct(Box, arguments).v; })(1, 2)") ==
           "9:2");
    assert(value("(function (a, b) { 'use strict'; a = 9; return (function (x, y) { "
                 "return x + ',' + y; }).apply(null, arguments); })(1, 2)") ==
           "1,2");

    // ---- Plain arrays keep their array semantics and fast paths -----------
    assert(value("JSON.stringify([1, 2, 3])") == "[1,2,3]");
    assert(value("JSON.stringify({ a: 1, b: 2 }, ['b'])") == "{\"b\":2}");
    assert(value("var arr = [1, 2, 3]; arr[0] = 9; arr.slice().join(',') + '/' + "
                 "(function (x, y, z) { return x + y + z; }).apply(null, arr)") == "9,2,3/14");
}
