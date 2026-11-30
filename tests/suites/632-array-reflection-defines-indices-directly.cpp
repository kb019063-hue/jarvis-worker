// Phase 632, finding 632: the generic descriptor path's plain-attributes
// shortcut for an array index called `object.set_property(key, value)` —
// assignment, where `Object.defineProperty` and `Reflect.defineProperty` are
// [[DefineOwnProperty]] (found in Phase 617, left open there). The rerouted
// definition goes through BuiltinsArray.cpp's validated own-index writer, so
// an inherited setter never runs, a sealed dense index refuses
// `configurable: true`, growth past a read-only length is refused the way
// the caller asks (Object throws, Reflect returns false), and a partial
// descriptor's missing fields keep what an existing element has rather than
// clobbering it. Every expected value below is Node v22.22.3's, by evaluating
// the same expression there.
TEST(array_reflection_defines_a_plain_index_without_set) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    run(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': wrong result');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }
        function poison() {
            var proto = {}, log = [];
            Object.defineProperty(proto, '1', {
                set: function (v) { log.push('set1(' + v + ')'); },
                get: function () { return 'G'; },
                configurable: true,
            });
            return { proto: proto, log: log };
        }
        function ownData(holder, key, value) {
            var d = Object.getOwnPropertyDescriptor(holder, key);
            return !!d && d.value === value && d.writable === true && d.enumerable === true &&
                d.configurable === true && !('get' in d) && !('set' in d);
        }

        // 1. A hole with an inherited setter: the definition makes the place
        //    its own and the setter never runs (the row's named defect).
        var p1 = poison();
        var a = [1, 2, 3]; delete a[1]; Object.setPrototypeOf(a, p1.proto);
        check('hole+setter: defined own', function () {
            var r = Reflect.defineProperty(a, '1', {value: 99, writable: true, enumerable: true, configurable: true});
            return r === true && ownData(a, '1', 99);
        });
        check('hole+setter: setter silent', function () { return p1.log.length === 0; });
        check('hole+setter: length unchanged', function () { return a.length === 3; });

        // 2. An in-range element with an inherited setter: the element is
        //    written through, the setter silent.
        var p2 = poison();
        var b = [7, 8, 9]; Object.setPrototypeOf(b, p2.proto);
        check('element+setter: written', function () {
            var r = Reflect.defineProperty(b, '1', {value: 33, writable: true, enumerable: true, configurable: true});
            return r === true && b[1] === 33 && ownData(b, '1', 33);
        });
        check('element+setter: setter silent', function () { return p2.log.length === 0; });

        // 3. Past the end with an inherited setter: the place is made, the
        //    length grows to cover it, the setter silent.
        var p3 = poison();
        var c = []; Object.setPrototypeOf(c, p3.proto);
        check('past-end+setter: made', function () {
            var r = Reflect.defineProperty(c, '1', {value: 5, writable: true, enumerable: true, configurable: true});
            return r === true && c[1] === 5 && c.length === 2 && ownData(c, '1', 5);
        });
        check('past-end+setter: setter silent', function () { return p3.log.length === 0; });

        // 4. A sealed dense index refuses configurable:true, and
        //    Reflect.defineProperty reports it rather than throwing.
        var d = [5]; Object.seal(d);
        check('sealed index refuses configurable:true', function () {
            var r = Reflect.defineProperty(d, '0', {configurable: true, value: 9, writable: true, enumerable: true});
            var desc = Object.getOwnPropertyDescriptor(d, '0');
            return r === false && desc.configurable === false && desc.value === 5;
        });
        // A sealed index still takes a new value with its attributes kept:
        // §10.1.6.3 allows a value change on a non-configurable *writable*
        // element, which a sealed array's places are.
        check('sealed index takes a value', function () {
            return Reflect.defineProperty(d, '0', {value: 6}) === true && d[0] === 6;
        });
        // A frozen index refuses the value change: its places are not
        // writable, and Object.defineProperty throws where Reflect reports.
        var fz = [5]; Object.freeze(fz);
        check('frozen index refuses a value', function () {
            return Reflect.defineProperty(fz, '0', {value: 6}) === false && fz[0] === 5;
        });
        check('frozen index through Object throws', function () {
            try { Object.defineProperty(fz, '0', {value: 7}); return false; }
            catch (err) { return err instanceof TypeError && fz[0] === 5; }
        });
        // A sealed index through Object takes the value.
        var sa = [5]; Object.seal(sa);
        check('sealed index through Object takes a value', function () {
            Object.defineProperty(sa, '0', {value: 7});
            return sa[0] === 7;
        });

        // 5. Growth past a read-only length: Reflect returns false, Object
        //    throws, and neither moves the length (§10.4.2.4 step 4.a).
        var e = []; Object.defineProperty(e, 'length', {writable: false});
        check('Reflect past read-only length is false', function () {
            var r = Reflect.defineProperty(e, '0', {value: 1, writable: true, enumerable: true, configurable: true});
            return r === false && e.length === 0 && !('0' in e);
        });
        var f = []; Object.defineProperty(f, 'length', {writable: false});
        check('Object past read-only length throws', function () {
            try { Object.defineProperty(f, '0', {value: 1, writable: true, enumerable: true, configurable: true}); return false; }
            catch (err) { return err instanceof TypeError && err.message.indexOf('read only length') !== -1; }
        });
        // An in-range place still writes on a read-only-length array.
        var g = [1, 2, 3]; Object.defineProperty(g, 'length', {writable: false});
        check('in-range on read-only length writes', function () {
            var r = Reflect.defineProperty(g, '1', {value: 42, writable: true, enumerable: true, configurable: true});
            return r === true && g[1] === 42 && g.length === 3;
        });

        // 6. Partial descriptor defaults: a descriptor with no value keeps
        //    what the element holds, and a new index's missing fields are
        //    false (§7.3.7 step 3).
        var h = [5, 6];
        check('no value keeps the element', function () {
            var r = Reflect.defineProperty(h, '0', {enumerable: true});
            return r === true && h[0] === 5;
        });
        var i = [1, 2, 3]; delete i[1];
        check('new index defaults false', function () {
            var r = Reflect.defineProperty(i, '1', {value: 7});
            var desc = Object.getOwnPropertyDescriptor(i, '1');
            return r === true && desc.value === 7 && desc.writable === false &&
                desc.enumerable === false && desc.configurable === false;
        });

        // 7. Object.defineProperties (plural) runs the same path: setters
        //    stay silent and the value lands own.
        var p7 = poison();
        var k = [7, 8, 9]; Object.setPrototypeOf(k, p7.proto);
        Object.defineProperties(k, {1: {value: 33, writable: true, enumerable: true, configurable: true}});
        check('defineProperties writes own, setter silent', function () {
            return k[1] === 33 && ownData(k, '1', 33) && p7.log.length === 0;
        });

        // 8. Object.defineProperty (throwing mode) defines over the poison
        //    too, with no setter and no throw.
        var p8 = poison();
        var m = [1, 2, 3]; delete m[1]; Object.setPrototypeOf(m, p8.proto);
        check('Object.defineProperty over the poison', function () {
            Object.defineProperty(m, '1', {value: 11, writable: true, enumerable: true, configurable: true});
            return ownData(m, '1', 11) && p8.log.length === 0;
        });
    )JS");

    const std::string failures = run("failures.join('\\n')");
    if (!failures.empty()) std::cerr << "632 suite: " << failures << "\n";
    assert(run("failures.length") == "0");

    // ------------------------------------------------------------------
    // The Array methods' own stores share the writer this routes through:
    // they still answer as they did (Phase 617 kept their behavior).
    // ------------------------------------------------------------------
    assert(run("JSON.stringify([1,2,3].map(function (x) { return x * 2; }))") == "[2,4,6]");
    assert(run("JSON.stringify([1,2,3,4].slice(1,3))") == "[2,3]");
    assert(run("JSON.stringify([1].concat([2,3]))") == "[1,2,3]");
    assert(run("JSON.stringify([1,2,3].fill(0))") == "[0,0,0]");
    // The JSON reviver path (Phase 617) is untouched by this rerouting.
    assert(run("JSON.parse('[0, 2.00]', function (k, v) { return k === '1' ? 99 : v; })[1]") == "99");
    // A non-array target is not this shortcut's business and still works.
    assert(run("(function(){ var o = {}; Reflect.defineProperty(o, '0', {value: 1, writable: true, enumerable: true, configurable: true}); return o[0]; })()") == "1");
}
