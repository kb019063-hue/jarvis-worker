// Phase 595, finding 595: Array built-ins spec conformance (Symbol.isConcatSpreadable,
// Array.prototype.concat, ToObject(this), Array.prototype.toString fallback, sparse
// property walks, CreateDataPropertyOrThrow, flat/flatMap length, join/includes/indexOf/
// copyWithin coercion order, and duplicate copyWithin removal).
TEST(array_builtin_conformance) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        var failures = [];
        function ok(what, got, want) {
            if (got !== want) {
                failures.push(what + ': got ' + String(got) + ', wanted ' + String(want));
            }
        }
        function throwsTypeError(what, fn) {
            try {
                fn();
                failures.push(what + ': expected TypeError, did not throw');
            } catch (e) {
                if (!e || e.name !== 'TypeError') {
                    failures.push(what + ': expected TypeError, got ' + String(e));
                }
            }
        }

        // 1. Symbol.isConcatSpreadable descriptor and Array.prototype.concat order/spreading.
        var sd = Object.getOwnPropertyDescriptor(Symbol, 'isConcatSpreadable');
        ok('Symbol.isConcatSpreadable type', typeof Symbol.isConcatSpreadable, 'symbol');
        ok('Symbol.isConcatSpreadable writable', sd && sd.writable, false);
        ok('Symbol.isConcatSpreadable enumerable', sd && sd.enumerable, false);
        ok('Symbol.isConcatSpreadable configurable', sd && sd.configurable, false);

        var order = [];
        var arrOrder = [];
        Object.defineProperty(arrOrder, 'constructor', {
            get: function () { order.push('constructor'); return Array; }
        });
        Object.defineProperty(arrOrder, Symbol.isConcatSpreadable, {
            get: function () { order.push('isConcatSpreadable'); return true; }
        });
        ok('concat result', arrOrder.concat(1).join(','), '1');
        ok('concat lookup order', order.join(','), 'constructor,isConcatSpreadable');

        var nonArray = { length: 0 };
        var ctorReads = 0;
        Object.defineProperty(nonArray, 'constructor', {
            get: function () { ctorReads++; }
        });
        var nonArrayJoined = Array.prototype.concat.call(nonArray, 4);
        ok('concat non-array ignores constructor', ctorReads, 0);
        ok('concat non-array length', nonArrayJoined.length, 2);
        ok('concat non-array elem 0', nonArrayJoined[0], nonArray);
        ok('concat non-array elem 1', nonArrayJoined[1], 4);

        var optOut = [1, 2];
        optOut[Symbol.isConcatSpreadable] = false;
        var optOutRes = [].concat(optOut);
        ok('concat opt-out length', optOutRes.length, 1);
        ok('concat opt-out element', optOutRes[0], optOut);

        var spreadObj = { 0: 'a', 1: 'b', length: 2 };
        spreadObj[Symbol.isConcatSpreadable] = true;
        ok('concat spreadable object', [].concat(spreadObj).join(','), 'a,b');

        var spreadSparse = { length: 4000 };
        spreadSparse[Symbol.isConcatSpreadable] = true;
        var sparseJoined = [].concat(spreadSparse);
        ok('concat spreadable sparse length', sparseJoined.length, 4000);
        ok('concat spreadable sparse hole', 0 in sparseJoined, false);

        var argsObj = (function () { 'use strict'; return arguments; })(10, 20);
        ok('concat arguments default', [].concat(argsObj).length, 1);
        argsObj[Symbol.isConcatSpreadable] = true;
        ok('concat arguments spreadable', [].concat(argsObj).join(','), '10,20');

        var strWrap = new String('hi');
        ok('concat string wrapper default', [].concat(strWrap).length, 1);
        strWrap[Symbol.isConcatSpreadable] = true;
        ok('concat string wrapper spreadable', [].concat(strWrap).join(','), 'h,i');
        ok('concat string primitive never spreads', [].concat('hi')[0], 'hi');

        var re = /abc/;
        ok('concat regexp default', [].concat(re)[0], re);
        re[Symbol.isConcatSpreadable] = true;
        re[0] = 7; re.length = 1;
        ok('concat regexp spreadable', [].concat(re).join(','), '7');

        var ta = new Uint8Array([3, 4]);
        ok('concat typed array default', [].concat(ta)[0], ta);
        ta[Symbol.isConcatSpreadable] = true;
        ok('concat typed array spreadable', [].concat(ta).join(','), '3,4');

        throwsTypeError('concat 2^53-1 overflow', function () {
            var big = { length: Number.MAX_SAFE_INTEGER };
            big[Symbol.isConcatSpreadable] = true;
            [1].concat(big);
        });
        var sawGetter0 = false;
        try {
            var nearMax = { length: Number.MAX_SAFE_INTEGER };
            Object.defineProperty(nearMax, 0, {
                get: function () { sawGetter0 = true; throw new RangeError('boom'); }
            });
            nearMax[Symbol.isConcatSpreadable] = true;
            [].concat(nearMax);
        } catch (e) {
            ok('concat near MAX_SAFE_INTEGER gets index 0', sawGetter0 && e.name === 'RangeError', true);
        }

        // 2. ToObject(this) and Array.prototype.toString intrinsic fallback.
        Boolean.prototype[0] = 9;
        Boolean.prototype.length = 1;
        var seenBoolBox = true;
        var seenEvery = Array.prototype.every.call(false, function (v, i, o) {
            seenBoolBox = (o instanceof Boolean);
            return v === 9;
        });
        ok('every ToObject(boolean)', seenEvery && seenBoolBox, true);
        var seenFilter = Array.prototype.filter.call(false, function () { return true; });
        ok('filter ToObject(boolean)', seenFilter.length === 1 && seenFilter[0] === 9, true);
        var seenMap = Array.prototype.map.call(false, function (v, i, o) { return o instanceof Boolean; });
        ok('map ToObject(boolean)', seenMap[0], true);
        var seenReduce = Array.prototype.reduce.call(false, function (acc, v, i, o) { return acc && (o instanceof Boolean); }, true);
        ok('reduce ToObject(boolean)', seenReduce, true);
        var seenReduceRight = Array.prototype.reduceRight.call(false, function (acc, v, i, o) { return acc && (o instanceof Boolean); }, true);
        ok('reduceRight ToObject(boolean)', seenReduceRight, true);
        var seenSome = Array.prototype.some.call(false, function (v, i, o) { return o instanceof Boolean; });
        ok('some ToObject(boolean)', seenSome, true);
        var seenForEach = false;
        Array.prototype.forEach.call(false, function (v, i, o) { seenForEach = (o instanceof Boolean); });
        ok('forEach ToObject(boolean)', seenForEach, true);
        delete Boolean.prototype[0];
        delete Boolean.prototype.length;

        ok('concat ToObject(true)', Array.prototype.concat.call(true)[0] instanceof Boolean, true);
        ok('toString(true) non-callable fallback', Array.prototype.toString.call(true), '[object Boolean]');
        var origObjToString = Object.prototype.toString;
        ok('delete Object.prototype.toString', delete Object.prototype.toString, true);
        ok('toString uses intrinsic %Object.prototype.toString% after delete',
           Array.prototype.toString.call({ join: 123, [Symbol.toStringTag]: 'Tag' }), '[object Tag]');
        Object.defineProperty(Object.prototype, 'toString', {
            value: origObjToString, writable: true, enumerable: false, configurable: true
        });

        // 3. CreateDataPropertyOrThrow on non-configurable properties and flat/flatMap length.
        function NonConfigTarget() {
            Object.defineProperty(this, '0', { configurable: false, writable: true, value: 0 });
        }
        throwsTypeError('Array.from iterable non-configurable', function () {
            Array.from.call(NonConfigTarget, [1]);
        });
        throwsTypeError('Array.from array-like non-configurable', function () {
            Array.from.call(NonConfigTarget, { length: 1, 0: 1 });
        });
        throwsTypeError('Array.of non-configurable', function () {
            Array.of.call(NonConfigTarget, 1);
        });
        [
            ['map', function (a) { return a.map(function (x) { return x; }); }],
            ['filter', function (a) { return a.filter(function () { return true; }); }],
            ['flat', function (a) { return a.flat(1); }],
            ['flatMap', function (a) { return a.flatMap(function (x) { return [x]; }); }],
            ['slice', function (a) { return a.slice(0); }],
            ['splice', function (a) { return a.splice(0, 1); }],
            ['concat', function (a) { return a.concat(2); }]
        ].forEach(function (pair) {
            throwsTypeError(pair[0] + ' non-configurable target property', function () {
                var a = [[1]];
                a.constructor = { [Symbol.species]: NonConfigTarget };
                pair[1](a);
            });
        });
        throwsTypeError('flat non-configurable accessor on Array target', function () {
            function AccessorArray() {
                var a = [];
                Object.defineProperty(a, '0', { set: function () {}, configurable: false });
                return a;
            }
            var a = [[1]];
            a.constructor = { [Symbol.species]: AccessorArray };
            a.flat(1);
        });

        function PlainSpecies() {}
        var fmSrc = [[10, 20]];
        fmSrc.constructor = { [Symbol.species]: PlainSpecies };
        var fmRes = fmSrc.flatMap(function (x) { return x; });
        ok('flatMap custom species instance', fmRes instanceof PlainSpecies, true);
        ok('flatMap custom species omits own length', Object.prototype.hasOwnProperty.call(fmRes, 'length'), false);
        ok('flatMap custom species elems', fmRes[0] + ',' + fmRes[1], '10,20');

        // 4. Sparse index walking (> kMaxDenseGap) and includes.
        var sparseArr = new Array();
        sparseArr[99999] = '';
        ok('indexOf sparse 99999', sparseArr.indexOf(''), 99999);
        ok('includes sparse 99999', sparseArr.includes(''), true);
        var mappedIdx = [];
        sparseArr.map(function (v, i) { mappedIdx.push(i); return v; });
        ok('map visits sparse 99999', mappedIdx.join(','), '99999');

        var maxArr = new Array(0, 1);
        maxArr[4294967294] = 2;
        maxArr[4294967295] = 3;
        ok('indexOf 2^32-2', maxArr.indexOf(2, 4294967290), 4294967294);
        ok('indexOf 2^32-1 non-element', maxArr.indexOf(3, 4294967290), -1);

        // 5. Spec ordering & copyWithin duplicate removal.
        ok('join empty separator with holes', [1, , , ].join(''), '1');
        var ajShrink = ['a', 'b'];
        ok('join captures length before separator shrink',
           ajShrink.join({ toString: function () { ajShrink.length = 1; return '-'; } }), 'a-');
        var ajGrow = ['a', 'b'];
        ok('join captures length before separator grow',
           ajGrow.join({ toString: function () { ajGrow.push('c'); return '-'; } }), 'a-b');

        var fromIndexCalls = 0;
        var fromProbe = { valueOf: function () { fromIndexCalls++; return 0; } };
        ok('includes length 0 skips fromIndex', [].includes(0, fromProbe), false);
        ok('indexOf length 0 skips fromIndex', [].indexOf(0, fromProbe), -1);
        ok('fromIndex not coerced at length 0', fromIndexCalls, 0);

        var cw = [0, 1, 2, 3, 4];
        Object.setPrototypeOf(cw, [10, 11, 12, 13, 14]);
        cw.copyWithin(0, { valueOf: function () { cw.length = 1; return 2; } });
        ok('copyWithin captures length before start coercion', cw[0] + ',' + cw[1] + ',' + cw[2], '12,13,14');

        // 6. Array.fromAsync closes an infinite async iterator and rejects array-like
        //    sources when CreateDataPropertyOrThrow fails on the target.
        var asyncClosed = false;
        var infiniteIter = {};
        infiniteIter[Symbol.asyncIterator] = function () {
            return {
                next: function () { return Promise.resolve({ value: 1, done: false }); },
                'return': function () { asyncClosed = true; return Promise.resolve({ done: true }); }
            };
        };
        var asyncThrew = false;
        Array.fromAsync.call(NonConfigTarget, infiniteIter).then(
            function () { failures.push('fromAsync should have rejected'); },
            function (e) { asyncThrew = (e && e.name === 'TypeError'); }
        );
        var asyncLikeThrew = false;
        Array.fromAsync.call(NonConfigTarget, { length: 1, 0: 1 }).then(
            function () { failures.push('fromAsync array-like should have rejected'); },
            function (e) { asyncLikeThrew = (e && e.name === 'TypeError'); }
        );
    )JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    std::string status = page.js.eval(
        "failures.length ? failures.join('\\n') : (asyncClosed && asyncThrew && asyncLikeThrew ? 'ok' : 'async:' + asyncClosed + ',' + asyncThrew + ',' + asyncLikeThrew)"
    ).to_string();
    if (status != "ok") std::cerr << status << "\n";
    assert(status == "ok");
}
