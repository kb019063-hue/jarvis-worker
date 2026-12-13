// A refused property write says which refusal it was.
//
// Phase 1073: `[[Set]]` has five ways to answer false, and the language's
// exception for each is a different sentence. This engine had one of them —
// the read-only sentence — for all five, and worded it wrong besides: it left
// the object out ("of object", where Node says "of object '#<Object>'").
// `Object.assign`, a strict `o.x = 2`, `Array.prototype.push` and
// `super.x = v` all went through it, so a page's error log named the wrong
// cause four times out of five. The fifth, "Cannot set property 'x' of this
// object", was invented here: no engine says it.
//
// Every expected string below is Node v22.22.3's, measured on the same source
// (`docs/phases/1073-a-refused-write-says-why.md` has the full matrix). The
// naming rules it encodes are V8's `Object::TypeOf` and
// `Object::NoSideEffectsToString`, read from V8's source and checked against
// Node: a read-only property names the *holder* of the descriptor (a getter
// on `A.prototype` says "#<A>" even when a `B` instance is written to), and an
// object is named `#<Ctor>` when its `toString` is still the builtin and it
// has a named `constructor`, and `[object Tag]` otherwise.
TEST(a_refused_write_says_why) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto value = [&](const char* source) { return js.eval(source).to_string(); };
    // The message of the TypeError a source throws, or "no throw".
    const auto refusal = [&](const char* source) {
        const std::string wrapped = std::string("(function () { try { ") + source +
                                    " } catch (e) { return e.name + ': ' + e.message; }"
                                    " return 'no throw'; })()";
        return js.eval(wrapped.c_str()).to_string();
    };

    // ---- 1. a data property whose [[Writable]] is false -------------------
    // `Object.assign` is `Set(…, true)`: the first refusal throws.
    assert(refusal("var o = {}; Object.defineProperty(o, 'x', { value: 1 });"
                   "Object.assign(o, { x: 2 });") ==
           "TypeError: Cannot assign to read only property 'x' of object '#<Object>'");
    // The same through a strict assignment, which is PutValue's road.
    assert(refusal("var o = Object.freeze({ x: 1 }); (function () { 'use strict'; o.x = 2; })();") ==
           "TypeError: Cannot assign to read only property 'x' of object '#<Object>'");
    // A frozen array says why through its index, not through its `length`.
    assert(refusal("var a = Object.freeze([1]); (function () { 'use strict'; a[0] = 2; })();") ==
           "TypeError: Cannot assign to read only property '0' of object '[object Array]'");

    // ---- 2. an accessor with no setter -----------------------------------
    // V8's kNoSetterInCallback: no quotes around the name, and the object
    // named after it — a different shape from the read-only sentence.
    assert(refusal("var o = { get x() { return 1; } }; Object.assign(o, { x: 2 });") ==
           "TypeError: Cannot set property x of #<Object> which has only a getter");
    assert(refusal("var h = { get x() { return 1; } }; var o = Object.create(h);"
                   "(function () { 'use strict'; o.x = 2; })();") ==
           "TypeError: Cannot set property x of #<Object> which has only a getter");
    // A class instance names its class, and a class's accessor names the class
    // that holds it — the *holder*, not the instance written to.
    assert(refusal("class C { get x() { return 1; } } Object.assign(new C(), { x: 2 });") ==
           "TypeError: Cannot set property x of #<C> which has only a getter");
    assert(refusal("class A { get x() { return 1; } } class B extends A {}"
                   "(function () { 'use strict'; new B().x = 2; })();") ==
           "TypeError: Cannot set property x of #<A> which has only a getter");
    // A native object with no `#<Ctor>` to give: a Map says "#<Map>", a Map
    // made with a plain object behind it says "[object Object]".
    assert(refusal("var m = new Map(); Object.defineProperty(m, 'x', { get: function () { return 1; } });"
                   "Object.assign(m, { x: 2 });") ==
           "TypeError: Cannot set property x of #<Map> which has only a getter");
    assert(refusal("var h = { get x() { return 1; } }; var o = Object.create(h);"
                   "Object.setPrototypeOf(o, h); Object.assign(o, { x: 2 });") ==
           "TypeError: Cannot set property x of #<Object> which has only a getter");

    // ---- 3. an object that is not extensible -----------------------------
    // V8's kObjectNotExtensible — and the index `push` would have used.
    assert(refusal("Object.assign(Object.preventExtensions({}), { y: 2 });") ==
           "TypeError: Cannot add property y, object is not extensible");
    assert(refusal("var f = Object.preventExtensions(function g() {});"
                   "(function () { 'use strict'; f.y = 1; })();") ==
           "TypeError: Cannot add property y, object is not extensible");
    assert(refusal("var a = Object.freeze([1]); a.push(2);") ==
           "TypeError: Cannot add property 1, object is not extensible");
    // A read-only `length` is the other half of that pair: `push` may not move
    // it, and V8 names `length` and the array, never the index.
    assert(refusal("var a = [1]; Object.defineProperty(a, 'length', { writable: false }); a.push(2);") ==
           "TypeError: Cannot assign to read only property 'length' of object '[object Array]'");

    // ---- 4. a read-only `length`, through a write -------------------------
    assert(refusal("var a = [1]; Object.defineProperty(a, 'length', { writable: false });"
                   "(function () { 'use strict'; a.length = 0; })();") ==
           "TypeError: Cannot assign to read only property 'length' of object '[object Array]'");

    // ---- what the old message got wrong on purpose -----------------------
    // The invented sentence is gone: there is no "of this object" left.
    assert(value("var o = Object.freeze({ x: 1 });"
                 "(function () { 'use strict'; try { o.x = 2; } catch (e) { return e.message; } })()")
               .find("of this object") == std::string::npos);

    // ---- how an object is named ------------------------------------------
    // `#<Ctor>` when `toString` is still Object.prototype.toString and the
    // constructor is a named function; `[object Tag]` when either is not.
    assert(refusal("function ro(o) { Object.defineProperty(o, 'x', { value: 1 }); return o; }"
                   "class C {} ; (function () { 'use strict'; ro(new C()).x = 2; })();") ==
           "TypeError: Cannot assign to read only property 'x' of object '#<C>'");
    assert(refusal("function ro(o) { Object.defineProperty(o, 'x', { value: 1 }); return o; }"
                   "var o = ro(Object.create(null)); (function () { 'use strict'; o.x = 2; })();") ==
           "TypeError: Cannot assign to read only property 'x' of object '[object Object]'");
    assert(refusal("function ro(o) { Object.defineProperty(o, 'x', { value: 1 }); return o; }"
                   "var o = ro(new Date()); (function () { 'use strict'; o.x = 2; })();") ==
           "TypeError: Cannot assign to read only property 'x' of object '[object Date]'");
    // The holder is named, so a plain object prototype behind a `B` instance
    // is "#<Object>" even though the instance is a `B`.
    assert(refusal("function ro(o) { Object.defineProperty(o, 'x', { value: 1 }); return o; }"
                   "var h = {}; class B {} ; var b = new B(); Object.setPrototypeOf(b, ro(h));"
                   "(function () { 'use strict'; b.x = 2; })();") ==
           "TypeError: Cannot assign to read only property 'x' of object '#<Object>'");
    // An error is described by its own message, and a function by its source.
    assert(refusal("var e = new TypeError('boom'); Object.defineProperty(e, 'x', { value: 1 });"
                   "Object.assign(e, { x: 2 });") ==
           "TypeError: Cannot assign to read only property 'x' of object 'TypeError: boom'");
    assert(refusal("function ro(o) { Object.defineProperty(o, 'x', { value: 1 }); return o; }"
                   "var f = ro(function f() {}); (function () { 'use strict'; f.x = 2; })();") ==
           "TypeError: Cannot assign to read only property 'x' of function 'function f() {}'");

    // ---- a symbol key is spelled as the language spells it ---------------
    assert(refusal("var s = Symbol('s'); var o = { get [s]() { return 1; } };"
                   "Object.assign(o, { [s]: 2 });") ==
           "TypeError: Cannot set property Symbol(s) of #<Object> which has only a getter");

    // ---- `super.x = v` names the holder, and reads the receiver ----------
    assert(refusal("class A { get x() { return 1; } } class B extends A {}"
                   "(function () { 'use strict'; new B().x = 2; })();") ==
           "TypeError: Cannot set property x of #<A> which has only a getter");

    // ---- what does not move ----------------------------------------------
    // `Reflect.set` answers false rather than throwing, whatever the cause.
    assert(value("var o = { get x() { return 1; } }; Reflect.set(o, 'x', 2)") == "false");
    assert(value("var o = Object.freeze({ x: 1 }); Reflect.set(o, 'x', 2)") == "false");
    // Sloppy mode still writes nothing and throws nothing.
    assert(value("var o = Object.freeze({ x: 1 }); o.x = 2; o.x") == "1");
    // A seal with an existing property still takes the write.
    assert(value("var o = Object.seal({ x: 1 }); Object.assign(o, { x: 2 }); o.x") == "2");
    // defineProperty keeps its own wording, which is not this sentence.
    assert(refusal("var o = {}; Object.defineProperty(o, 'x', { value: 1, configurable: false });"
                   "Object.defineProperty(o, 'x', { value: 2 });") ==
           "TypeError: Cannot redefine property: x");
    assert(refusal("Object.defineProperty(Object.preventExtensions({}), 'y', { value: 1 });") ==
           "TypeError: Cannot define property y, object is not extensible");
}
