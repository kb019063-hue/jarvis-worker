// `%TypedArray%.from` and `.of` make their result through the receiver, and
// only then map into it.
//
// §23.2.2.1 step 8 (and §23.2.2.2 step 5) calls TypedArrayCreateFromConstructor
// with the receiver and the length, and the loop that follows maps each element
// and Sets it into the object that came back. The engine used to build its own
// view from the mapped values and never called the receiver as a constructor,
// so:
//
//     Int32Array.from.call(function () { return target; }, [0, 1, 2], v => {
//         if (v === 1) rab.resize(1);   // shrink the buffer the result shares
//         return v + 10;
//     })
//
// was refused with "not a typed array constructor", where the standard returns
// `target` (now length 1, holding 10). The mapper runs after the result exists,
// and it sees the result's buffer as it is at that moment.
//
// Two things here are not the engine's own choice and were checked against
// Node v22: the order of the constructor call, the getters and the mapper, and
// the element conversion. The probes in `expect` below come from Node.
//
// `%TypedArray%` itself is a constructor. The engine had stopped treating it as
// a function once a property was written on it: `typeof
// Object.getPrototypeOf(Int8Array)` said "object", and `new` on it and
// `TypedArray.from` both reported "is not a constructor". The cell it hangs
// under was made without its function value, so `make_object` gave back a plain
// object. Now `typeof` is "function" and the abstract class says what it should.
TEST(typedarray_from_constructs_before_it_maps) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- %TypedArray% is a function, and a constructor that refuses ------
    {
        const std::string out = run(R"JS(
            (function () {
                var TA = Object.getPrototypeOf(Int8Array);
                var r = [typeof TA];
                try { new TA(0); } catch (e) { r.push(e.constructor.name); }
                try { TA.from([]); } catch (e) { r.push(e.constructor.name); }
                return r.join(',');
            })()
        )JS");
        assert(out == "function,TypeError,TypeError");
    }

    // ---- the mapper runs after the result is made, and sees its buffer ----
    {
        const std::string out = run(R"JS(
            (function () {
                var rab = new ArrayBuffer(3, { maxByteLength: 5 });
                var target = new Int8Array(rab);
                var result = Int32Array.from.call(function () { return target; }, [0, 1, 2], function (v) {
                    if (v === 1) rab.resize(1);
                    return v + 10;
                });
                return [result === target, result.length, result[0]].join(',');
            })()
        )JS");
        assert(out == "true,1,10");
    }

    // ---- a result of the wrong kind, or too short, is a TypeError ---------
    {
        const std::string out = run(R"JS(
            (function () {
                var r = [];
                try { Int8Array.from.call(function () { return {}; }, [1]); } catch (e) { r.push(e.constructor.name); }
                try { Int8Array.from.call(function () { return new Int8Array(1); }, [1, 2]); } catch (e) { r.push(e.constructor.name); }
                r.push(Int8Array.from.call(function () { return new Int8Array(5); }, [1, 2]).join(','));
                return r.join('|');
            })()
        )JS");
        assert(out == "TypeError|TypeError|1,2,0,0,0");
    }

    // ---- a receiver that is not a constructor is refused -----------------
    {
        const std::string out = run(R"JS(
            (function () {
                var r = [];
                var f = Int8Array.from;
                try { f([1]); } catch (e) { r.push(e.constructor.name); }
                try { Int8Array.from.call({}, [1]); } catch (e) { r.push(e.constructor.name); }
                return r.join(',');
            })()
        )JS");
        assert(out == "TypeError,TypeError");
    }

    // ---- elements are converted into the result's type, on the way in ----
    {
        const std::string out = run(R"JS(
            (function () {
                return [Int8Array.from([300, 1], function (x) { return x; }).join(),
                        Int8Array.of(300, -129).join(),
                        Float64Array.from.call(Int8Array, [1.5]).constructor.name].join('|');
            })()
        )JS");
        assert(out == "44,1|44,127|Int8Array");
    }

    // ---- the order of the constructor, the getters and the mapper --------
    {
        const std::string out = run(R"JS(
            (function () {
                var log = [];
                var o = { length: 2, get 0() { log.push('g0'); return 1; }, get 1() { log.push('g1'); return 2; } };
                Int8Array.from.call(function (n) { log.push('ctor' + n); return new Int8Array(n); }, o, function (x) { log.push('m'); return x; });
                return log.join(',');
            })()
        )JS");
        assert(out == "ctor2,g0,m,g1,m");
    }
    {
        const std::string out = run(R"JS(
            (function () {
                var log = [];
                var it = { [Symbol.iterator]() { var i = 0; return { next() { log.push('n' + i); return { done: i >= 2, value: i++ }; } }; } };
                Int8Array.from.call(function (n) { log.push('ctor' + n); return new Int8Array(n); }, it, function (x) { log.push('m' + x); return x; });
                return log.join(',');
            })()
        )JS");
        assert(out == "n0,n1,n2,ctor2,m0,m1");
    }

    // ---- the subclass and the array-like source still work ---------------
    {
        const std::string out = run(R"JS(
            (function () {
                class S extends Uint8Array {}
                var s = S.from([1, 2]);
                var t = S.of(7);
                return [s instanceof S, s.constructor.name, s.join(), t instanceof S, t.join(),
                        Int8Array.from({ length: 2, 0: 4, 1: 5 }).join(), Int8Array.from({}).length].join('|');
            })()
        )JS");
        assert(out == "true|S|1,2|true|7|4,5|0");
    }
}
