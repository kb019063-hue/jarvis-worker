// `%TypedArray%.prototype.map` and `filter` make their result through the
// species constructor.
//
// §23.2.3.20 map and §23.2.3.11 filter end with TypedArraySpeciesCreate
// (§23.2.4.1): SpeciesConstructor(O, default), then the same construction and
// checks `from` makes. The engine copied the values into a view with the
// receiver's prototype, so @@species was never read. Three things a script can
// see:
//
//     a species constructor is not called (its getter counts 0 calls, not 1)
//     a species that makes another element type gives that type's values
//     a species that returns a non-view, or a view too short, is a TypeError
//
// The order is observable too. map makes the result before the first callback,
// with the length, and stores each mapped value as it is produced. filter makes
// it after every callback, with the count of kept values.
//
// Every expectation below is Node v22's output for the same program.
TEST(typedarray_map_and_filter_take_their_result_from_species) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the default is the receiver's own constructor, and subclasses stay -
    {
        const std::string out = run(R"JS(
            (function () {
                class S extends Uint8Array {}
                var m = new Int8Array([1, 2]).map(function (x) { return x * 2; });
                var f = new Int8Array([1, 2, 3]).filter(function (x) { return x > 1; });
                var sm = new S([1, 2]).map(function (x) { return x; });
                var sf = new S([1, 2, 3]).filter(function (x) { return x != 2; });
                return [m.constructor.name, m.join(), f.constructor.name, f.join(),
                        sm instanceof S, sm.join(), sf instanceof S, sf.join()].join('|');
            })()
        )JS");
        assert(out == "Int8Array|2,4|Int8Array|2,3|true|1,2|true|1,3");
    }

    // ---- the species getter is read once, and the callbacks run in order ----
    {
        const std::string out = run(R"JS(
            (function () {
                var n = 0, log = [];
                var a = new Int8Array([1, 2]);
                a.constructor = {};
                Object.defineProperty(a.constructor, Symbol.species, { get: function () {
                    n++; log.push('species');
                    return function (len) { log.push('ctor' + len); return new Int8Array(len); };
                } });
                a.map(function (x) { log.push('cb'); return x; });
                var mapLog = log.join(',') + '|' + n;
                log = [];
                a.filter(function (x) { log.push('cb'); return true; });
                return mapLog + '#' + log.join(',');
            })()
        )JS");
        assert(out == "species,ctor2,cb,cb|1#cb,cb,species,ctor2");
    }

    // ---- a species that makes another element type stores into that type ---
    {
        const std::string out = run(R"JS(
            (function () {
                var a = new Int8Array([1, 2]);
                a.constructor = {};
                Object.defineProperty(a.constructor, Symbol.species, { get: function () { return Float64Array; } });
                var r = a.map(function (x) { return x + 0.5; });
                var b = new Int8Array([1]);
                b.constructor = {};
                Object.defineProperty(b.constructor, Symbol.species, { get: function () { return Uint8Array; } });
                return r.constructor.name + ',' + r.join() + '|' + b.map(function () { return 300; }).join();
            })()
        )JS");
        assert(out == "Float64Array,1.5,2.5|44");
    }

    // ---- a species that is not a typed array, or is too short, is a TypeError
    {
        const std::string out = run(R"JS(
            (function () {
                var r = [];
                var a = new Int8Array([1, 2]);
                a.constructor = {};
                Object.defineProperty(a.constructor, Symbol.species, { get: function () { return function () { return {}; }; } });
                try { a.map(function (x) { return x; }); } catch (e) { r.push(e.constructor.name); }
                var b = new Int8Array([1, 2]);
                b.constructor = {};
                Object.defineProperty(b.constructor, Symbol.species, { get: function () { return function () { return new Int8Array(1); }; } });
                try { b.map(function (x) { return x; }); } catch (e) { r.push(e.constructor.name); }
                return r.join(',');
            })()
        )JS");
        assert(out == "TypeError,TypeError");
    }

    // ---- an undefined species falls back to the default; a non-object or a
    // non-constructor species is a TypeError --------------------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var r = [];
                var a = new Int8Array([1]);
                a.constructor = {};
                Object.defineProperty(a.constructor, Symbol.species, { get: function () { return undefined; } });
                r.push(a.map(function (x) { return x; }).constructor.name);
                var b = new Int8Array([1]);
                b.constructor = 1;
                try { b.map(function (x) { return x; }); } catch (e) { r.push(e.constructor.name); }
                var c = new Int8Array([1]);
                c.constructor = {};
                Object.defineProperty(c.constructor, Symbol.species, { get: function () { return function () { return 1; }; } });
                try { c.map(function (x) { return x; }); } catch (e) { r.push(e.constructor.name); }
                return r.join(',');
            })()
        )JS");
        assert(out == "Int8Array,TypeError,TypeError");
    }

    // ---- map stores as it goes: a result that shrinks under the mapper ------
    {
        const std::string out = run(R"JS(
            (function () {
                var rab = new ArrayBuffer(3, { maxByteLength: 5 });
                var res;
                var a = new Int8Array([0, 1, 2]);
                a.constructor = {};
                Object.defineProperty(a.constructor, Symbol.species, { get: function () {
                    return function () { res = new Int8Array(rab); return res; };
                } });
                a.map(function (v) { if (v === 1) rab.resize(1); return v + 10; });
                return res.length + ',' + res[0];
            })()
        )JS");
        assert(out == "1,10");
    }
}
