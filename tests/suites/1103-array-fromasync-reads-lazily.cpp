// Phase 1103, finding 1103: `Array.fromAsync` reads its source lazily.
//
// The call runs only the synchronous prefix — the iterator acquisition, the
// result's construction, and the first `next()` call (for an array-like, the
// length and the first element read) — and every step after that runs on the
// microtask queue, once the caller has had its turn. A mutation after the call
// is therefore seen by every step but the first. Before, the whole walk ran
// inside the call: `items.push(4)` after `Array.fromAsync(items)` was lost,
// and four test262 cases (`asyncitems-array-add/mutate/remove/add-to-singleton`)
// failed. The order below is Node v22.22.3's, probed case by case.
TEST(array_fromasync_reads_its_source_lazily) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function ok(what, got, want) {
            if (String(got) !== String(want)) failures.push(what + ': got ' + got + ', wanted ' + want);
        }

        // ---- a sync iterable: one step sync, the rest after the return ----
        var items = [1, 2, 3];
        var p0 = Array.fromAsync(items);
        items.push(4);
        items[0] = 7;
        items[1] = 8;
        p0.then(function (r) { ok('syncMutate', JSON.stringify(r), '[1,8,3,4]'); },
                function (e) { failures.push('syncMutate rejected: ' + e.message); });

        var log = [];
        var src = {};
        src[Symbol.iterator] = function () {
            log.push('@@iterator');
            var i = 0;
            return { next: function () {
                log.push('next' + i);
                return i++ < 1 ? { value: 5, done: false } : { value: 0, done: true };
            } };
        };
        log.push('call');
        var p1 = Array.fromAsync(src);
        log.push('returned');
        p1.then(function (r) {
            log.push('settled:' + JSON.stringify(r));
            ok('syncOrder', log.join('|'), 'call|@@iterator|next0|returned|next1|settled:[5]');
        }, function (e) { failures.push('syncOrder rejected: ' + e.message); });

        // ---- an async iterable: the same shape ----
        var alog = [];
        var asrc = {};
        asrc[Symbol.asyncIterator] = function () {
            alog.push('@@asyncIterator');
            var i = 0;
            return { next: function () {
                alog.push('next' + i);
                return Promise.resolve(i++ < 1 ? { value: 5, done: false }
                                              : { value: 0, done: true });
            } };
        };
        alog.push('call');
        var p2 = Array.fromAsync(asrc);
        alog.push('returned');
        p2.then(function (r) {
            alog.push('settled:' + JSON.stringify(r));
            ok('asyncOrder', alog.join('|'), 'call|@@asyncIterator|next0|returned|next1|settled:[5]');
        }, function (e) { failures.push('asyncOrder rejected: ' + e.message); });

        // ---- an array-like: length and element 0 sync, the rest after ----
        var blog = [];
        var bsrc = { get length() { blog.push('get length'); return 2; },
                     get 0() { blog.push('get 0'); return 'a'; },
                     get 1() { blog.push('get 1'); return 'b'; } };
        blog.push('call');
        var p3 = Array.fromAsync(bsrc);
        blog.push('returned');
        p3.then(function (r) {
            blog.push('settled:' + JSON.stringify(r));
            ok('arrayLikeOrder', blog.join('|'), 'call|get length|get 0|returned|get 1|settled:["a","b"]');
        }, function (e) { failures.push('arrayLikeOrder rejected: ' + e.message); });

        var ali = { length: 3, 0: 1, 1: 2, 2: 3 };
        var p4 = Array.fromAsync(ali);
        ali[1] = 8;
        delete ali[2];
        p4.then(function (r) { ok('arrayLikeMutate', JSON.stringify(r), '[1,8,null]'); },
                function (e) { failures.push('arrayLikeMutate rejected: ' + e.message); });

        // ---- the constructor runs in the prefix, the mapper after ----
        var clog = [];
        var csrc = {};
        csrc[Symbol.iterator] = function () {
            clog.push('@@iterator');
            return { next: function () { return { done: true }; } };
        };
        function C() { clog.push('constructed'); }
        var p5 = Array.fromAsync.call(C, csrc);
        clog.push('returned');
        p5.then(function () { ok('ctorOrder', clog.join('|'), '@@iterator|constructed|returned'); },
                function (e) { failures.push('ctorOrder rejected: ' + e.message); });

        var mlog = [];
        mlog.push('call');
        var p6 = Array.fromAsync([1, 2], function (v) { mlog.push('map' + v); return v * 10; });
        mlog.push('returned');
        p6.then(function (r) {
            mlog.push('settled:' + JSON.stringify(r));
            ok('mapOrder', mlog.join('|'), 'call|returned|map1|map2|settled:[10,20]');
        }, function (e) { failures.push('mapOrder rejected: ' + e.message); });

        // ---- abrupt prefix steps reject; none throws out of the call ----
        function expectReject(what, fn, wantName) {
            var p;
            try {
                p = fn();
            } catch (e) {
                failures.push(what + ': threw sync: ' + e.message);
                return;
            }
            p.then(function () { failures.push(what + ': resolved'); },
                   function (e) { ok(what, e.name, wantName); });
        }
        var badGet = {};
        Object.defineProperty(badGet, Symbol.iterator, { get: function () { throw new Error('boom'); } });
        expectReject('throwingGetter', function () { return Array.fromAsync(badGet); }, 'Error');
        var badNext = {};
        badNext[Symbol.iterator] = function () { return { next: function () { throw new Error('n0'); } }; };
        expectReject('throwingNext', function () { return Array.fromAsync(badNext); }, 'Error');
        var nonObj = {};
        nonObj[Symbol.iterator] = function () { return 42; };
        expectReject('nonObjectIterator', function () { return Array.fromAsync(nonObj); }, 'TypeError');
        var nonFn = {};
        nonFn[Symbol.iterator] = function () { return { next: 7 }; };
        expectReject('nonCallableNext', function () { return Array.fromAsync(nonFn); }, 'TypeError');
        expectReject('badMapper', function () { return Array.fromAsync([1], 42); }, 'TypeError');
        var badLen = { get length() { throw new Error('L'); } };
        expectReject('throwingLength', function () { return Array.fromAsync(badLen); }, 'Error');

        // ---- values: the wrapper awaits, fromAsync itself does not ----
        var p7 = Array.fromAsync([Promise.resolve(1), 2]);
        p7.then(function (r) { ok('syncValues', JSON.stringify(r), '[1,2]'); },
                function (e) { failures.push('syncValues rejected: ' + e.message); });
        var pav = {};
        pav[Symbol.asyncIterator] = function () {
            var i = 0, vals = [Promise.resolve(1), 2];
            return { next: function () {
                return Promise.resolve(i < vals.length ? { value: vals[i++], done: false }
                                                       : { value: undefined, done: true });
            } };
        };
        var p8 = Array.fromAsync(pav);
        p8.then(function (r) { ok('asyncValuesRaw', JSON.stringify(r), '[{},2]'); },
                function (e) { failures.push('asyncValuesRaw rejected: ' + e.message); });
        var p9 = Array.fromAsync({ length: 2, 0: Promise.resolve(1), 1: 2 });
        p9.then(function (r) { ok('arrayLikeValues', JSON.stringify(r), '[1,2]'); },
                function (e) { failures.push('arrayLikeValues rejected: ' + e.message); });
    )JS");

    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    std::string failed = js.eval("failures.length ? failures.join('\\n') : ''").to_string();
    if (!failed.empty()) std::cerr << failed << "\n";
    assert(failed.empty());
}
