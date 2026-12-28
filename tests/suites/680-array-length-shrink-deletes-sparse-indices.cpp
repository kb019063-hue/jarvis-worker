// Phase 680, finding 680: a shorter array length deletes the sparse indices it
// passes, when the assignment `a.length = n` makes the shrink. A plain data
// index written past the dense storage (`a[4294967294] = 1`) lives in the
// property map, and the assignment path swept the map only when an accessor
// was present, so the index survived the shrink. `Object.defineProperty(a,
// 'length', ...)` was right all along. Both paths are checked here, and every
// expectation was taken from Node v22.22.3 on the same statements.
TEST(array_length_shrink_deletes_sparse_indices_on_assignment) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var failures = [];
        function same(got, want, what) {
            if (got !== want) failures.push(what + ': ' + got + ' !== ' + want);
        }
        function throwsTypeError(f, what) {
            try { f(); } catch (e) {
                if (e && e.name === 'TypeError') return;
                failures.push(what + ': threw ' + (e && e.name));
                return;
            }
            failures.push(what + ': did not throw');
        }

        // 1. The reported case: a plain sparse index is gone after a shorter
        //    assignment, through both spellings of the same algorithm.
        var a = [0, 1, 2];
        a[4294967294] = 4294967294;
        a.length = 2;
        same(a[4294967294], undefined, 'assignment: sparse index after shrink');
        same(Object.prototype.hasOwnProperty.call(a, '4294967294'), false, 'assignment: sparse index still own');
        same(a.length, 2, 'assignment: length after shrink');

        var b = [0, 1, 2];
        b[4294967294] = 1;
        Object.defineProperty(b, 'length', { value: 2 });
        same(b[4294967294], undefined, 'defineProperty: sparse index after shrink');
        same(b.length, 2, 'defineProperty: length after shrink');

        // 2. Lower sparse indices go too, and so does a configurable index
        //    that is not the last one.
        var c = [0, 1, 2];
        c[4294967290] = 7;
        c[60] = 8;
        c.length = 5;
        same(c.length, 5, 'several sparse: length');
        same(c[4294967290], undefined, 'several sparse: far index');
        same(c[60], undefined, 'several sparse: index 60');

        // 3. An index below the new length stays.
        var d = [];
        d[1000] = 5;
        d.length = 1001;
        same(d[1000], 5, 'index below new length survives');
        same(d.length, 1001, 'length above the index');

        // 4. A non-configurable sparse index stops the shrink: the length ends
        //    just past it. In sloppy code the assignment is silent; in strict
        //    code it throws TypeError.
        var e = [0, 1, 2];
        Object.defineProperty(e, '4294967290', { value: 7, writable: true, enumerable: true, configurable: false });
        e.length = 2;
        same(e.length, 4294967291, 'non-configurable sparse: length');
        same(e[4294967290], 7, 'non-configurable sparse: value');
        throwsTypeError(function () {
            'use strict';
            var f = [0, 1, 2];
            Object.defineProperty(f, '4294967290', { value: 7, writable: true, enumerable: true, configurable: false });
            f.length = 2;
        }, 'strict assignment past a non-configurable sparse index');

        // 5. Reflect.set reports the refusal instead of throwing.
        var g = [0, 1, 2];
        Object.defineProperty(g, '50', { value: 7, writable: true, enumerable: true, configurable: false });
        same(Reflect.set(g, 'length', 2), false, 'Reflect.set past a non-configurable index');
        same(g.length, 51, 'Reflect.set: length stops past the index');

        // 6. A sealed array keeps its places, and its length cannot shrink
        //    past them. The sparse index is not deleted.
        var h = [0, 1, 2];
        h[4294967290] = 7;
        Object.seal(h);
        h.length = 2;
        same(h.length, 4294967291, 'sealed: length');
        same(h[4294967290], 7, 'sealed: sparse index kept');

        // 7. A sealed array may still grow.
        var i = [0];
        i[5] = 1;
        Object.seal(i);
        i.length = 10;
        same(i.length, 10, 'sealed array grows');

        // 8. An accessor on a sparse index is deleted too (this was the case
        //    the old gate covered).
        var j = [0, 1];
        Object.defineProperty(j, '4294967290', { get: function () { return 1; }, configurable: true });
        j.length = 1;
        same(j.length, 1, 'accessor: length');
        same(Object.prototype.hasOwnProperty.call(j, '4294967290'), false, 'accessor: index deleted');

        // 9. Growing and shrinking keeps the low places and clears the high.
        var k = [1, 2, 3];
        k.length = 10;
        k[9] = 9;
        k.length = 4;
        same(k.length, 4, 'grow then shrink: length');
        same(k[2], 3, 'grow then shrink: low place kept');
        same(k[9], undefined, 'grow then shrink: high place gone');

        // 10. Length zero clears everything.
        var m = [1];
        m[4294967294] = 2;
        m.length = 0;
        same(m.length, 0, 'length 0: length');
        same(Object.keys(m).length, 0, 'length 0: no keys');
    )JS");

    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << failed << "\n";
    assert(failed.empty());
}
