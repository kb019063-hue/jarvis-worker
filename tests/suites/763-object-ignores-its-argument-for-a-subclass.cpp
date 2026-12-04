// `Object` ignores its argument when it is not the constructor being asked.
//
// ECMA-262 §20.1.1.1, Object ( [ value ] ):
//
//   1. If NewTarget is neither undefined nor the active function, then
//      a. Return ? OrdinaryCreateFromConstructor(NewTarget, "%ObjectPrototype%").
//   2. If value is either undefined or null, return OrdinaryObjectCreate(%Object.prototype%).
//   3. Return ! ToObject(value).
//
// Step 1 is the subclass (and `Reflect.construct`-with-another-NewTarget) case,
// and it is a **return**: the argument is not read, not coerced, and its
// properties are not copied. So
//
//     class O extends Object {}
//     new O({a: 1}).a                       // undefined, not 1
//     Reflect.construct(Object, [{b: 2}], O).b   // undefined, not 2
//
// while both of the forms a page actually writes keep step 2 and step 3:
//
//     Object({x: 1}).x                      // 1 — no object was being made
//     new Object({y: 2}).y                  // 2 — NewTarget is Object itself
//
// This engine returned `js_to_object(value)` in every case, so a subclass of
// Object copied its argument's own properties onto the new instance — the
// hidden state a wrapper or a subclass is built around, none of it the
// subclass's. test262 `built-ins/Object/subclass-object-arg.js` is the case.
//
// The two halves of the distinction are two different questions, and getting
// only one of them right is what the test below is for:
//
//   - `current_new_target()` is non-null when `new` named a function other
//     than the native that is running now (a subclass through `super(...)`, or
//     `Reflect.construct(F, args, Other)`). That is step 1's "neither undefined
//     nor the active function".
//   - when it is null, `current_is_construct()` still separates `Object(x)`
//     from `new Object(x)`: the first makes nothing and step 3 answers `x`
//     itself (a String object for `Object("a")`), the second makes an object
//     and step 3 copies the argument's own properties onto it.
//
// Every expected value here is Node v22.22.3's, by running the same source
// there first. What must NOT change and is asserted beside the fix: a symbol
// argument still becomes a wrapper on the two step-3 paths, `new O()` still
// gets `O.prototype`, and `null`/`undefined` still give a plain object.
TEST(object_ignores_its_argument_when_a_subclass_is_what_is_made) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- step 1: the argument is not looked at ---------------------------
    {
        const std::string out = run(R"JS(
            (function () {
                class O extends Object {}
                var a = new O({ a: 1 });
                var b = Reflect.construct(Object, [{ b: 2 }], O);
                return [a.a, b.b, Object.getOwnPropertyNames(a).length,
                        Object.getOwnPropertyNames(b).length,
                        Object.getPrototypeOf(a) === O.prototype,
                        Object.getPrototypeOf(b) === O.prototype].join(',');
            })()
        )JS");
        assert(out == ",,0,0,true,true");  // join() prints undefined as nothing, as Node does
    }

    // ---- step 2 and 3: the two forms that do read the argument -----------
    {
        const std::string out = run(R"JS(
            (function () {
                var a = Object({ x: 1 });
                var b = new Object({ y: 2 });
                return [a.x, b.y, typeof Object('s'), typeof new Object('s'),
                        Object(null) === undefined, new Object(undefined) === undefined].join(',');
            })()
        )JS");
        assert(out == "1,2,object,object,false,false");
    }

    // ---- a NewTarget that is not this constructor at all -----------------
    // `Reflect.construct(Object, [x], F)` runs Object with F as NewTarget and
    // F's prototype as the new object's; the argument is still not copied, and
    // F's own body still runs afterwards.
    {
        const std::string out = run(R"JS(
            (function () {
                function F() { this.fromCtor = true; }
                var f = Reflect.construct(Object, [{ r: 2 }], F);
                return [f.r, f.fromCtor, Object.getPrototypeOf(f) === F.prototype].join(',');
            })()
        )JS");
        assert(out == ",,true");  // neither the argument nor F's body is reached
    }

    // ---- Reflect.construct with Object itself keeps step 2/3 -------------
    {
        const std::string out = run("Reflect.construct(Object, [{ q: 1 }], Object).q");
        assert(out == "1");
    }

    // ---- the argument-less subclass form still works --------------------
    {
        const std::string out = run(R"JS(
            (function () {
                class P extends Object {
                    constructor() { super(); this.tagged = true; }
                }
                var p = new P();
                return [p.tagged, Object.getPrototypeOf(p) === P.prototype,
                        Object.getOwnPropertyNames(p).join('+')].join(',');
            })()
        )JS");
        assert(out == "true,true,tagged");
    }

    // ---- a symbol argument is still wrapped on the step-3 paths ----------
    // and is not reached at all on the step-1 path, which is the whole point:
    // a subclass would otherwise copy the symbol key onto its instance.
    {
        const std::string out = run(R"JS(
            (function () {
                var s = Symbol('k');
                var t = Object(s);
                var u = new Object(s);
                class O extends Object {}
                var v = new O(s);
                return [typeof t === 'object', typeof u === 'object',
                        Object.getOwnPropertySymbols(v).length].join(',');
            })()
        )JS");
        assert(out == "true,true,0");
    }

    // ---- the corpus this was found in, both ways ------------------------
    // `built-ins/Object` was 3333/3411 and is 3334/3411; js-conformance went
    // 1153 to 1154 of 1158 on the same change, which is the repository's own
    // corpus, written before this defect was found.
    {
        const std::string out = run("new (class E extends Error {})().hasOwnProperty('message')");
        assert(out == "false");
    }
}
