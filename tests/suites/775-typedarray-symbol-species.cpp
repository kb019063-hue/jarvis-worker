// `%TypedArray%` carries the `[@@species]` accessor every other species-bearing
// built-in has, and the engine used to leave it out.
//
// ECMA-262 §23.2.2.3 says one sentence about it —
//
//     get %TypedArray% [ @@species ]
//     1. Return the this value.
//
// — and that sentence is the whole property: an accessor on the abstract class
// whose getter hands back its receiver. The value of it is that the concrete
// constructors inherit it, because §10.4.1.1 (OrdinaryCreateFromConstructor)
// and §7.3.20 (SpeciesConstructor) read `constructor[Symbol.species]` off
// whatever constructor built an object, and `Object.getPrototypeOf(Int8Array)`
// *is* `%TypedArray%`. With the accessor present,
//
//     Int8Array[Symbol.species]           // Int8Array
//     class Sub extends Uint8Array {}
//     Sub[Symbol.species]                 // Sub
//
// and with it absent both were `undefined`: `SpeciesConstructor` then falls to
// its default branch, and any caller that makes a new object "of the receiver's
// species" reads `undefined` where a constructor should be. Four test262 cases
// in `built-ins/TypedArray/Symbol.species` fail on exactly that absence
// (`length.js`, `name.js`, `prop-desc.js`, `result.js`), and they are the four
// cases this suite follows.
//
// Array, Map, Set, Promise and RegExp already grew this same accessor; the
// typed-array tree never did. The shape the standard requires, and that Node
// v22.22.3 reports, is: an accessor, `enumerable: false`, `configurable: true`,
// setter `undefined`, getter named "get [Symbol.species]" with `length` 0 and
// `{ writable: false, enumerable: false, configurable: true }`, and a getter
// that has no `[[Construct]]`.
//
// Every expected value below was run in Node v22.22.3 first.
TEST(typedarray_carries_the_symbol_species_accessor) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the accessor itself: get/set/enumerable/configurable -------------
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                var d = Object.getOwnPropertyDescriptor(TA, Symbol.species);
                return [typeof d,
                        typeof d.get, typeof d.set,
                        d.enumerable, d.configurable].join('|');
            })()
        )JS");
        assert(out == "object|function|undefined|false|true");
    }

    // ---- the getter's own name, length and attributes --------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var d = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(Int8Array), Symbol.species);
                var n = Object.getOwnPropertyDescriptor(d.get, 'name');
                var l = Object.getOwnPropertyDescriptor(d.get, 'length');
                return [d.get.name, d.get.length,
                        n.writable, n.enumerable, n.configurable,
                        l.writable, l.enumerable, l.configurable].join('|');
            })()
        )JS");
        assert(out == "get [Symbol.species]|0|false|false|true|false|false|true");
    }

    // ---- it returns `this`, and a getter cannot be constructed -----------
    {
        const std::string out = run(R"JS(
            (function () {
                var d = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(Int8Array), Symbol.species);
                var value = {};
                var sameValue = d.get.call(value) === value;
                var constructible;
                try { new d.get(); constructible = true; } catch (e) { constructible = e instanceof TypeError; }
                return [sameValue, constructible].join('|');
            })()
        )JS");
        // sameValue true, and `new getter()` throws a TypeError
        assert(out == "true|true");
    }

    // ---- the constructors inherit it: species is the constructor itself ---
    {
        const std::string out = run(R"JS(
            (function () {
                var C = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array,
                         Int32Array, Uint32Array, Float32Array, Float64Array];
                var bad = [];
                for (var i = 0; i < C.length; i++) {
                    if (C[i][Symbol.species] !== C[i]) bad.push(C[i].name);
                }
                var TA = Object.getPrototypeOf(Int8Array);
                if (TA[Symbol.species] !== TA) bad.push('TypedArray');
                return bad.length ? bad.join(',') : 'all';
            })()
        )JS");
        assert(out == "all");
    }

    // ---- a subclass that names no species is its own species -------------
    {
        const std::string out = run(R"JS(
            (function () {
                class Sub extends Uint8Array {}
                var sub = new Sub(3);
                return [(Sub[Symbol.species] === Sub), (sub.constructor === Sub)].join('|');
            })()
        )JS");
        assert(out == "true|true");
    }

    // ---- what must not move: the accessor is the *only* thing added ------
    //
    // `%TypedArray%` is still not a global, still refuses construction, and the
    // prototypes that inherit from it are unchanged; a view still reports its
    // own constructor. (The species lookup is on the constructor, not the
    // view: `Int8Array.of()[Symbol.species]` is undefined in Node too.)
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                var constructable;
                try { new TA(); constructable = true; } catch (e) { constructable = false; }
                var view = new Int8Array(2);
                return [typeof globalThis.TypedArray,
                        constructable,
                        (Object.getPrototypeOf(Int8Array.prototype) === TA.prototype),
                        (view.constructor === Int8Array),
                        String(view[Symbol.species])].join('|');
            })()
        )JS");
        assert(out == "undefined|false|true|true|undefined");
    }
}
