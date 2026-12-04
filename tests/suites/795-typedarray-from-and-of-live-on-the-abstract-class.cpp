// `%TypedArray%.from` and `%TypedArray%.of` live on the abstract class, and
// the engine used to put them on each of the nine concrete constructors
// instead.
//
// §23.2.2.1 and §23.2.2.2 make both methods properties of `%TypedArray%`:
//
//     %TypedArray% . own property names
//     Node: ["length","name","prototype","of","from"]
//     engine before this phase: ["length","name","prototype"]
//     Int8Array . own property names
//     Node: ["length","name","prototype","BYTES_PER_ELEMENT"]
//     engine before this phase: [...,"from","of"]
//
// The observable difference is not bookkeeping. `Object.getPrototypeOf(Int8Array)`
// *is* `%TypedArray%`, so with the methods on the concrete constructors
// `TypedArray.from` was `undefined` — the whole `built-ins/TypedArray/from` and
// `/of` directories call it exactly that way, and every one of them failed with
// "from is not a function". Putting the two on the abstract class also makes
// the function objects shared, which is what the standard intends:
// `Int8Array.from === Uint8Array.from` is true in a browser.
//
// The receiver, not the function, decides the view — `Int8Array.from([1,2,3])`
// and `Float64Array.from([1,2,3])` are the same function object reached through
// two constructors, and §23.2.1.3 reads `this`'s `[[TypedArrayName]]` and
// `this.prototype`. A subclass therefore stays a subclass:
//
//     class Sub extends Uint8Array {}
//     Sub.from([1,2,3]).constructor   // Sub
//
// The property shapes are §17's: { writable: true, enumerable: false,
// configurable: true }, so neither is a constructor either —
// `new TypedArray.from([])` is a TypeError.
//
// Zero of this file's expectations come from Node for the last case: see
// `from collects before it converts` below.
TEST(typedarray_from_and_of_live_on_the_abstract_class) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- where the two methods live, on the abstract class and nowhere else
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                return [Object.getOwnPropertyNames(TA).sort().join(','),
                        Object.getOwnPropertyNames(Int8Array).sort().join(',')].join('/');
            })()
        )JS");
        assert(out == "from,length,name,of,prototype/BYTES_PER_ELEMENT,length,name,prototype");
    }

    // ---- the property shapes §17 gives a built-in method ------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                var f = Object.getOwnPropertyDescriptor(TA, 'from');
                var o = Object.getOwnPropertyDescriptor(TA, 'of');
                return [f.writable, f.enumerable, f.configurable, f.value.name, f.value.length,
                        o.writable, o.enumerable, o.configurable, o.value.name, o.value.length].join('|');
            })()
        )JS");
        assert(out == "true|false|true|from|1|true|false|true|of|0");
    }

    // ---- one function object, shared by every constructor ----------------
    {
        const std::string out = run(R"JS(
            (function () {
                return [Int8Array.from === Uint8Array.from,
                        Int8Array.of === Float64Array.of].join('|');
            })()
        )JS");
        assert(out == "true|true");
    }

    // ---- the receiver decides the element type ---------------------------
    {
        const std::string out = run(R"JS(
            (function () {
                return [Int8Array.from([1,2,3]).constructor.name,
                        Float64Array.from([1.5,2.5]).constructor.name,
                        Uint16Array.of(1,2,3).constructor.name,
                        Int8Array.from([1,2,3]).join(','),
                        Float64Array.from([1.5,2.5]).join(',')].join('|');
            })()
        )JS");
        assert(out == "Int8Array|Float64Array|Uint16Array|1,2,3|1.5,2.5");
    }

    // ---- a subclass that names no element type stays the subclass --------
    {
        const std::string out = run(R"JS(
            (function () {
                class Sub extends Uint8Array {}
                var s = Sub.from([1,2,3]), o = Sub.of(4,5);
                return [s.constructor.name, s instanceof Sub,
                        o.constructor.name, o instanceof Sub].join('|');
            })()
        )JS");
        assert(out == "Sub|true|Sub|true");
    }

    // ---- a method has no [[Construct]] (§10.2.4) -------------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                var threw = false;
                try { new TA.from([]); } catch (e) { threw = e instanceof TypeError; }
                return String(threw);
            })()
        )JS");
        assert(out == "true");
    }

    // ---- an iterable's own error comes out before any refusal ------------
    //
    // §23.2.2.1 reads the source (step 5, GetMethod) before it constructs
    // anything (step 6c/8), so `%TypedArray%.from` on a throwing iterable is
    // the iterable's error, not a TypeError about `%TypedArray%`. Getting this
    // order wrong turned six test262 cases from their own error into a
    // TypeError of the engine's.
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                var iter = {};
                iter[Symbol.iterator] = function () {
                    return { next: function () { throw new Error('USER'); } };
                };
                var first;
                try { TA.from(iter); first = 'no throw'; } catch (e) { first = e.message; }
                var second;
                try { TA.from([]); second = 'no throw'; } catch (e) { second = e.name; }
                return [first, second].join('|');
            })()
        )JS");
        assert(out == "USER|TypeError");
    }

    // ---- `from` collects every element before it converts any -----------
    //
    // §23.2.2.1 step 6a collects with IteratorToList, step 6b fixes `len` from
    // what was collected, and only step 6e converts. So an element whose
    // `valueOf` empties the source array cannot shorten the result:
    // `built-ins/TypedArray/from/iterated-array-changed-by-tonumber.js` asserts
    // length 3 and `ta[2] === 2`, and says why in its own comment.
    //
    // **This is the one case in this suite that is not checked against Node.**
    // Node v22.22.3 answers `0` here — its `from` converts while it iterates —
    // while its own array iterator, driven by hand, collects the 2 correctly.
    // The standard and the test262 case agree with this engine, so the case is
    // an assertion of the spec, not a copy of Node.
    {
        const std::string out = run(R"JS(
            (function () {
                var values = [0, {
                    valueOf: function () { values.length = 0; return 100; }
                }, 2];
                var ta = Int32Array.from(values);
                return [ta.length, ta[0], ta[1], ta[2]].join(',');
            })()
        )JS");
        assert(out == "3,0,100,2");
    }

    // ---- the mapper and thisArg reach the callback ------------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var ctx = { k: 10 };
                return Int8Array.from([1,2], function (v, i) { return v + i + this.k; }, ctx).join(',');
            })()
        )JS");
        assert(out == "11,13");
    }

    // ---- an array-like source still goes by index, and `of()` is empty ---
    {
        const std::string out = run(R"JS(
            (function () {
                var arrayLike = { length: 2, 0: 7, 1: 8 };
                return [Int8Array.from(arrayLike).join(','), Uint8Array.of().length].join('|');
            })()
        )JS");
        assert(out == "7,8|0");
    }
}
