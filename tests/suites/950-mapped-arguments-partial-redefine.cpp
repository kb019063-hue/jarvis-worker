// Phase 950, finding 950: mapped arguments places lost their value and mapping
// on partial redefines and refused deletes.
//
// In a sloppy simple function, `arguments` is a mapped arguments exotic object
// (ECMA-262 §10.4.4). Three defects broke partial redefines and deletes:
//
//   1. `MappedArguments::remove` cleared `m_names[index]` *before* checking
//      whether the own property was configurable (or sealed/frozen), so a
//      refused `delete arguments[0]` after `{ configurable: false }` dropped
//      the mapping and exposed the `undefined` placeholder in `properties`.
//   2. `define_parsed_descriptor` read stale `array_elements[index]` (before a first partial
//      redefine) or the `undefined` placeholder `existing->second` (on a
//      second partial redefine such as `{ writable: false }` after
//      `{ configurable: false }`) without asking `exotic->host_value`, and
//      forwarded that value through `JsValue::define_property`, overwriting
//      the parameter binding and snapshotting `undefined`.
//   3. `descriptor_for` skipped `host_value` on still-dense elements;
//      `Object.freeze` left mapped indices live instead of snapshotting and
//      unmapping them (§7.3.15); `define_parsed_descriptor` refused valid redefines on
//      sealed dense elements and turned slots into holes before validating;
//      and `make_arguments_object` mapped unpassed and non-final duplicate
//      parameter names instead of following §10.4.4.7 steps 17-21.
//
// All expectations except the two noted V8 12.4 quirks (`enumerable:false`
// then `configurable:false`, and `Object.freeze` after `enumerable:false`,
// both verified against ECMA-262 §10.4.4.2 / §7.3.15) match Node v22.22.3
// byte for byte. test262 `language/arguments-object`: 243 -> 257 of 263
// (+14 gained, 0 lost; all 43 `language/arguments-object/mapped/*` pass).

namespace {
void expect950(JsInterpreter& js, const char* what, const char* src, const std::string& want) {
    const std::string got = js.eval(src).to_string();
    if (got != want) {
        std::fprintf(stderr, "      [950] %s\n        got:  %s\n        want: %s\n",
                     what, got.c_str(), want.c_str());
    }
    assert(got == want);
}

constexpr const char* kPrelude950 = R"JS(
function errName950(f) {
    try { f(); return 'no-throw'; }
    catch (e) { return e && e.constructor ? e.constructor.name : String(e); }
}
function fmtDesc950(d) {
    if (!d) return 'undefined';
    if ('get' in d || 'set' in d) {
        return 'acc:' + typeof d.get + ',' + typeof d.set + ',e=' + d.enumerable + ',c=' + d.configurable;
    }
    return 'data:' + String(d.value) + ',w=' + d.writable + ',e=' + d.enumerable + ',c=' + d.configurable;
}
)JS";
} // namespace

TEST(mapped_arguments_keep_binding_and_value_on_partial_redefine) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(kPrelude950);

    // Task repro and all four sloppy non-configurable delete shapes.
    expect950(js, "nonconfigurable sloppy delete keeps value and mapping", R"JS(
(function (a) {
    Object.defineProperty(arguments, '0', { configurable: false });
    var r = [delete arguments[0], a, arguments[0]];
    a = 2;
    r.push(a, arguments[0]);
    arguments[0] = 3;
    r.push(a, arguments[0]);
    Object.defineProperty(arguments, '0', { value: 4 });
    r.push(a, arguments[0]);
    return r.join(',');
})(1)
)JS", "false,1,1,2,2,3,3,4,4");

    // All four strict non-configurable delete shapes plus Reflect.deleteProperty.
    expect950(js, "nonconfigurable strict and Reflect delete keep mapping", R"JS(
(function (a) {
    Object.defineProperty(arguments, '0', { configurable: false });
    var args = arguments;
    var r = [errName950(function () { 'use strict'; delete args[0]; }), a, arguments[0]];
    a = 5;
    r.push(a, arguments[0]);
    Object.defineProperty(arguments, '0', { value: 6 });
    r.push(a, arguments[0]);
    arguments[0] = 7;
    r.push(a, arguments[0]);
    r.push(Reflect.deleteProperty(arguments, '0'));
    a = 8;
    r.push(a, arguments[0]);
    return r.join(',');
})(1)
)JS", "TypeError,1,1,5,5,6,6,7,7,false,8,8");

    // Consecutive non-configurable then non-writable redefines snapshot live value.
    expect950(js, "consecutive nonconfigurable then nonwritable", R"JS(
(function (a) {
    Object.defineProperty(arguments, '0', { configurable: false });
    Object.defineProperty(arguments, '0', { writable: false });
    var d1 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
    var r = [a, arguments[0], d1];
    a = 2;
    r.push(a, arguments[0], fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0')));
    return r.join('|');
})(1)
)JS", "1|1|data:1,w=false,e=true,c=false|2|1|data:1,w=false,e=true,c=false");

    expect950(js, "nonconfigurable then param assign then nonwritable", R"JS(
(function (a) {
    Object.defineProperty(arguments, '0', { configurable: false });
    a = 2;
    Object.defineProperty(arguments, '0', { writable: false });
    var d1 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
    a = 3;
    var d2 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
    return [a, arguments[0], d1, d2].join('|');
})(1)
)JS", "3|2|data:2,w=false,e=true,c=false|data:2,w=false,e=true,c=false");

    expect950(js, "nonconfigurable nonenumerable then param assign then nonwritable", R"JS(
(function (a) {
    Object.defineProperty(arguments, '0', { configurable: false, enumerable: false });
    a = 2;
    Object.defineProperty(arguments, '0', { writable: false });
    var d1 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
    a = 3;
    var d2 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
    return [a, arguments[0], d1, d2].join('|');
})(1)
)JS", "3|2|data:2,w=false,e=false,c=false|data:2,w=false,e=false,c=false");

    expect950(js, "nonconfigurable then defineProperty value then nonwritable", R"JS(
(function (a) {
    Object.defineProperty(arguments, '0', { configurable: false });
    Object.defineProperty(arguments, '0', { value: 2 });
    Object.defineProperty(arguments, '0', { writable: false });
    var r = [a, arguments[0]];
    a = 3;
    r.push(a, arguments[0]);
    return r.join(',');
})(1)
)JS", "2,2,3,2");

    // Parameter reassigned before first partial redefine, and dense getOwnPropertyDescriptor.
    expect950(js, "param assign before partial redefine and dense descriptor", R"JS(
[
    (function (a) { a = 2; Object.defineProperty(arguments, '0', { configurable: false }); return [a, arguments[0], Object.getOwnPropertyDescriptor(arguments, '0').value].join(','); })(1),
    (function (a) { a = 2; Object.defineProperty(arguments, '0', { enumerable: false }); return [a, arguments[0], Object.getOwnPropertyDescriptor(arguments, '0').value].join(','); })(1),
    (function (a) { a = 2; Object.defineProperty(arguments, '0', { writable: false }); a = 9; return [a, arguments[0], Object.getOwnPropertyDescriptor(arguments, '0').value].join(','); })(1),
    (function (a) { a = 2; Object.defineProperty(arguments, '0', {}); a = 9; return [a, arguments[0], Object.getOwnPropertyDescriptor(arguments, '0').value].join(','); })(1),
    (function (a) { a = 42; return fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0')); })(1)
].join(' ; ')
)JS", "2,2,2 ; 2,2,2 ; 9,2,2 ; 9,9,9 ; data:42,w=true,e=true,c=true");

    // Attribute-only redefines keep mapping and prior attribute bits (§10.4.4.2).
    // Note: Node v22.22.3 (V8 12.4) agrees on `{enumerable:false, configurable:false}`
    // together but has a dictionary-arguments bug when applied sequentially.
    expect950(js, "repeated attribute-only redefines preserve flags and mapping", R"JS(
[
    (function (a) {
        Object.defineProperty(arguments, '0', { enumerable: false, configurable: false });
        a = 7;
        var d1 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
        a = 8;
        Object.defineProperty(arguments, '0', {});
        var d2 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
        return [a, arguments[0], d1, d2].join('|');
    })(1),
    (function (a) {
        Object.defineProperty(arguments, '0', { enumerable: false });
        a = 7;
        Object.defineProperty(arguments, '0', { configurable: false });
        var d1 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
        a = 8;
        Object.defineProperty(arguments, '0', {});
        var d2 = fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'));
        return [a, arguments[0], d1, d2].join('|');
    })(1)
].join(' ;; ')
)JS", "8|8|data:7,w=true,e=false,c=false|data:8,w=true,e=false,c=false ;; "
      "8|8|data:7,w=true,e=false,c=false|data:8,w=true,e=false,c=false");

    // Explicit undefined value keeps mapping; value + writable:false updates then unmaps.
    expect950(js, "explicit undefined and value+nonwritable", R"JS(
[
    (function (a) {
        Object.defineProperty(arguments, '0', { configurable: false });
        Object.defineProperty(arguments, '0', { value: undefined });
        var r = [String(a), String(arguments[0])];
        a = 11;
        return r.concat([String(a), String(arguments[0])]).join(',');
    })(1),
    (function (a) {
        Object.defineProperty(arguments, '0', { value: 2, writable: false });
        var r = [a, arguments[0]];
        a = 3;
        arguments[0] = 4;
        return r.concat([a, arguments[0], fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'))]).join(',');
    })(1)
].join(' ; ')
)JS", "undefined,undefined,11,11 ; 2,2,3,2,data:2,w=false,e=true,c=true");

    // Refused redefines on non-configurable mapped place leave mapping intact.
    expect950(js, "refused redefines keep mapping", R"JS(
(function (a) {
    var args = arguments;
    Object.defineProperty(args, '0', { configurable: false });
    var e1 = errName950(function () { Object.defineProperty(args, '0', { configurable: true }); });
    var e2 = errName950(function () { Object.defineProperty(args, '0', { get: function () { return 99; } }); });
    var e3 = errName950(function () { Object.defineProperty(args, '0', { enumerable: false }); });
    var r = Reflect.defineProperty(args, '0', { configurable: true });
    a = 55;
    return [e1, e2, e3, r, a, args[0], fmtDesc950(Object.getOwnPropertyDescriptor(args, '0'))].join('|');
})(1)
)JS", "TypeError|TypeError|TypeError|false|55|55|data:55,w=true,e=true,c=false");

    // Post-unmap SameValue checks including -0 vs +0.
    expect950(js, "post-unmap SameValue and negative zero", R"JS(
[
    (function (a) {
        Object.defineProperty(arguments, '0', { configurable: false });
        a = 2;
        Object.defineProperty(arguments, '0', { writable: false });
        return [
            Reflect.defineProperty(arguments, '0', { value: 2 }),
            Reflect.defineProperty(arguments, '0', { value: 3 }),
            Reflect.defineProperty(arguments, '0', { writable: true }),
            a, arguments[0]
        ].join(',');
    })(1),
    (function (a) {
        Object.defineProperty(arguments, '0', { configurable: false });
        a = -0;
        Object.defineProperty(arguments, '0', { writable: false });
        return [
            Object.is(arguments[0], -0),
            Reflect.defineProperty(arguments, '0', { value: -0 }),
            Reflect.defineProperty(arguments, '0', { value: +0 })
        ].join(',');
    })(1)
].join(' ; ')
)JS", "true,false,false,2,2 ; true,true,false");

    // Accessor redefine unmaps without altering parameter; partial redefine keeps getter.
    expect950(js, "accessor redefine unmaps cleanly", R"JS(
[
    (function (a) {
        var box = 10;
        Object.defineProperty(arguments, '0', { get: function () { return box; }, set: function (v) { box = v; } });
        var r = [a, arguments[0]];
        a = 20;
        arguments[0] = 30;
        return r.concat([a, arguments[0], box, fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'))]).join('|');
    })(1),
    (function (a) {
        Object.defineProperty(arguments, '0', { get: function () { return 77; }, configurable: true });
        Object.defineProperty(arguments, '0', { enumerable: false });
        return [a, arguments[0], fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'))].join('|');
    })(1)
].join(' ;; ')
)JS", "1|10|20|30|30|acc:function,function,e=true,c=true ;; 1|77|acc:function,undefined,e=false,c=true");

    // Object.seal keeps mapping and allows legal redefines without punching holes on refusal;
    // Object.freeze snapshots live value and unmaps (§7.3.15).
    expect950(js, "seal and freeze on mapped arguments", R"JS(
[
    (function (a) {
        var args = arguments;
        Object.seal(args);
        var del = delete args[0];
        var e1 = errName950(function () { Object.defineProperty(args, '0', { enumerable: false }); });
        var e2 = errName950(function () { Object.defineProperty(args, '0', { configurable: true }); });
        var e3 = errName950(function () { Object.defineProperty(args, '0', { get: function () { return 9; } }); });
        a = 2;
        var okVal = Reflect.defineProperty(args, '0', { value: 3 });
        var mid = [del, e1, e2, e3, '0' in args, okVal, a, args[0]];
        a = 4;
        var okW = Reflect.defineProperty(args, '0', { writable: false });
        a = 5;
        return mid.concat([okW, a, args[0], fmtDesc950(Object.getOwnPropertyDescriptor(args, '0'))]).join('|');
    })(1),
    (function (a) {
        a = 2;
        Object.freeze(arguments);
        var del = delete arguments[0];
        a = 3;
        arguments[0] = 4;
        return [
            del, a, arguments[0],
            Reflect.defineProperty(arguments, '0', { value: 2 }),
            Reflect.defineProperty(arguments, '0', { value: 9 }),
            Reflect.defineProperty(arguments, '0', { writable: true }),
            fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'))
        ].join('|');
    })(1),
    (function (a) {
        Object.defineProperty(arguments, '0', { enumerable: false });
        a = 12;
        Object.freeze(arguments);
        a = 13;
        return [a, arguments[0], fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'))].join('|');
    })(1)
].join(' ;; ')
)JS", "false|TypeError|TypeError|TypeError|true|true|3|3|true|5|4|data:4,w=false,e=true,c=false ;; "
      "false|3|2|true|false|false|data:2,w=false,e=true,c=false ;; "
      "13|12|data:12,w=false,e=false,c=false");

    // §10.4.4.7: unpassed and non-final duplicate parameter names stay unmapped.
    expect950(js, "unpassed and duplicate parameters", R"JS(
[
    (function (a, b) {
        b = 99;
        var before = ['0' in arguments, '1' in arguments, arguments[0], String(arguments[1])];
        Object.defineProperty(arguments, '1', { value: 5, writable: true, enumerable: true, configurable: true });
        b = 88;
        return before.concat([b, arguments[1]]).join(',');
    })(1),
    (function (a, a) {
        var r = [a, arguments[0], arguments[1]];
        arguments[0] = 10;
        r.push(a, arguments[0], arguments[1]);
        a = 20;
        r.push(a, arguments[0], arguments[1]);
        return r.join(',');
    })(1, 2),
    (function (a, a) {
        var r = [String(a), arguments[0]];
        a = 9;
        return r.concat([a, arguments[0], '1' in arguments]).join(',');
    })(1)
].join(' ; ')
)JS", "true,false,1,undefined,88,5 ; 2,1,2,2,10,2,20,10,20 ; undefined,1,9,1,false");

    // Descriptor getter side-effect, configurable delete+redefine, Object helpers, callee intact.
    expect950(js, "getter side effect, delete+redefine, object helpers, callee", R"JS(
[
    (function (a) {
        Object.defineProperty(arguments, '0', { configurable: false });
        Object.defineProperty(arguments, '0', { get writable() { a = 99; return false; } });
        var mid = [a, arguments[0]];
        a = 100;
        return mid.concat([a, arguments[0]]).join(',');
    })(1),
    (function (a) {
        var d = delete arguments[0];
        Object.defineProperty(arguments, '0', { value: 5, configurable: false });
        var r = [d, a, arguments[0]];
        a = 6;
        return r.concat([a, arguments[0], fmtDesc950(Object.getOwnPropertyDescriptor(arguments, '0'))]).join(',');
    })(1),
    (function named(a, b) {
        Object.defineProperty(arguments, '0', { configurable: false });
        a = 20;
        return [
            arguments.callee === named,
            Object.keys(arguments).join('.'),
            Object.values(arguments).join('.'),
            Object.entries(arguments).map(function (p) { return p[0] + '=' + p[1]; }).join('.'),
            Object.assign({}, arguments)[0],
            Array.prototype.slice.call(arguments).join('.')
        ].join(',');
    })(1, 2)
].join(' ; ')
)JS", "99,99,100,99 ; true,1,5,6,5,data:5,w=false,e=false,c=false ; true,0.1,20.2,0=20.1=2,20,20.2");
}
