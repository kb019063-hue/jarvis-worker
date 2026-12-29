// Phase 1623, finding 1623: the Explicit Resource Management built-ins —
// `DisposableStack`, `AsyncDisposableStack` and `SuppressedError` — did not
// exist. `typeof` answered "undefined" for all three and a page naming one
// got a ReferenceError, where Chromium 158 and the standard give it the
// stack; the pinned test262 corpus measured 0 passes in 219 files
// (`built-ins/DisposableStack` 93, `built-ins/AsyncDisposableStack` 104,
// `built-ins/SuppressedError` 22), every failure the missing global. Node
// v22.22.3 answers "undefined" for the three as well, so the measure here is
// the corpus's own assertions, and this suite pins the same behaviours in
// engine form: registration (use/adopt/defer) and its refusals, reverse-order
// disposal with the failure chain, `move`, the `disposed` accessor, the
// ReferenceError a disposed stack answers with, `SuppressedError`'s shape,
// and the async stack's awaited, rejecting disposal — including the one
// extra job-queue turn a disposal of only nullish values performs
// (AsyncDisposeResources' needsAwait step).
//
// On the base this suite is red at its first check: the globals are absent.
TEST(disposable_stacks_and_suppressed_error_exist) {
    TestPage page;
    using namespace litebird;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name)); }
    }
    function throwsWith(fn, typeName) {
        try { fn(); } catch (e) { return e && e.name === typeName; }
        return false;
    }
    if (typeof DisposableStack !== 'function' || typeof AsyncDisposableStack !== 'function' ||
        typeof SuppressedError !== 'function') {
        return 'the resource-management globals are absent';
    }
    var DS = DisposableStack, ADS = AsyncDisposableStack, SE = SuppressedError;

    check('the three globals are constructors', function () {
        return typeof DS === 'function' && typeof ADS === 'function' && typeof SE === 'function' &&
            DS.length === 0 && ADS.length === 0 && SE.length === 3 &&
            DS.name === 'DisposableStack' && ADS.name === 'AsyncDisposableStack' && SE.name === 'SuppressedError';
    });
    check('the stacks refuse a call without new', function () {
        return throwsWith(function () { DS(); }, 'TypeError') &&
            throwsWith(function () { ADS(); }, 'TypeError');
    });
    check('prototype chains', function () {
        return Object.getPrototypeOf(SE) === Error &&
            Object.getPrototypeOf(SE.prototype) === Error.prototype &&
            Object.getPrototypeOf(DS.prototype) === Object.prototype &&
            Object.getPrototypeOf(ADS.prototype) === Object.prototype &&
            Object.prototype.toString.call(new DS()) === '[object DisposableStack]' &&
            Object.prototype.toString.call(new ADS()) === '[object AsyncDisposableStack]';
    });
    check('SuppressedError carries ErrorData', function () {
        var e = new SE('err', 'sup', 'msg');
        return e instanceof SE && e instanceof Error && Error.isError(e) === true &&
            typeof e.stack === 'string';
    });
    check('SuppressedError properties, in order and undenumerated', function () {
        var e = new SE('err', 'sup', 'msg');
        var keys = Object.getOwnPropertyNames(e);
        var d = Object.getOwnPropertyDescriptor(e, 'error');
        var bare = new SE(1, 2);
        return keys.indexOf('message') + 1 === keys.indexOf('error') &&
            keys.indexOf('error') + 1 === keys.indexOf('suppressed') &&
            e.message === 'msg' && e.error === 'err' && e.suppressed === 'sup' &&
            d.enumerable === false && d.writable === true && d.configurable === true &&
            !Object.prototype.hasOwnProperty.call(bare, 'message') && bare.message === '' &&
            !Object.prototype.hasOwnProperty.call(SE.prototype, 'error') &&
            !Object.prototype.hasOwnProperty.call(SE.prototype, 'suppressed');
    });
    check('SuppressedError message conversion can throw its own error', function () {
        var boom = new RangeError('x');
        var caught;
        try { new SE(1, 2, { toString: function () { throw boom; } }); }
        catch (e) { caught = e; }
        return caught === boom;
    });
    check('disposal runs backwards, method called on its value with no arguments', function () {
        var log = [], s = new DS(), res = {
            tag: 'res',
            [Symbol.dispose]: function () { log.push(this.tag + ':' + arguments.length); },
        };
        s.defer(function () { log.push('d1'); });
        s.use(res);
        s.defer(function () { log.push('d2'); });
        var ret = s.dispose();
        return ret === undefined && log.join(';') === 'd2;res:0;d1' && s.disposed === true;
    });
    check('adopt calls its callback on the value, receiver undefined, and returns it', function () {
        var value = { n: 1 }, seenThis = 'unset', seenArg, s = new DS();
        var ret = s.adopt(value, function (v) {
            'use strict';
            seenThis = this; seenArg = v;
        });
        s.dispose();
        return ret === value && seenThis === undefined && seenArg === value;
    });
    check('use returns its value and allows nullish, adopt allows primitives', function () {
        var s = new DS(), got = [];
        var res = { [Symbol.dispose]: function () {} };
        return s.use(res) === res && s.use(null) === null && s.use(undefined) === undefined &&
            s.adopt(42, function (v) { got.push(v); }) === 42 &&
            (s.dispose(), got.join() === '42');
    });
    check('multiple failures chain newest-outermost; one failure stands alone', function () {
        var e1 = new Error('1'), e2 = new Error('2'), e3 = new Error('3'), s = new DS(), caught;
        s.defer(function () { throw e1; });
        s.defer(function () { throw e2; });
        s.defer(function () { throw e3; });
        try { s.dispose(); } catch (e) { caught = e; }
        var only = new DS(), caughtSingle;
        only.defer(function () { throw e2; });
        try { only.dispose(); } catch (e) { caughtSingle = e; }
        return caught instanceof SE && caught.error === e1 &&
            caught.suppressed instanceof SE && caught.suppressed.error === e2 &&
            caught.suppressed.suppressed === e3 && caughtSingle === e2 &&
            s.disposed === true && only.disposed === true;
    });
    check('a disposed stack refuses with ReferenceError and does not re-run', function () {
        var runs = 0, s = new DS();
        s.defer(function () { runs++; });
        s.dispose();
        s.dispose();
        return runs === 1 &&
            throwsWith(function () { s.defer(function () {}); }, 'ReferenceError') &&
            throwsWith(function () { s.use({ [Symbol.dispose]: function () {} }); }, 'ReferenceError') &&
            throwsWith(function () { s.adopt({}, function () {}); }, 'ReferenceError') &&
            throwsWith(function () { s.move(); }, 'ReferenceError');
    });
    check('registration refusals are TypeErrors', function () {
        var s = new DS();
        return throwsWith(function () { s.use(42); }, 'TypeError') &&
            throwsWith(function () { s.use({}); }, 'TypeError') &&
            throwsWith(function () { s.use({ [Symbol.dispose]: null }); }, 'TypeError') &&
            throwsWith(function () { s.use({ [Symbol.dispose]: 9 }); }, 'TypeError') &&
            throwsWith(function () { s.adopt({}, 42); }, 'TypeError') &&
            throwsWith(function () { s.defer('x'); }, 'TypeError');
    });
    check('the brand refuses strangers', function () {
        var get = Object.getOwnPropertyDescriptor(DS.prototype, 'disposed').get;
        return throwsWith(function () { DS.prototype.dispose.call({}); }, 'TypeError') &&
            throwsWith(function () { DS.prototype.dispose.call(42); }, 'TypeError') &&
            throwsWith(function () { get.call({}); }, 'TypeError') &&
            throwsWith(function () { DS.prototype.use.call({}, null); }, 'TypeError');
    });
    check('disposed is a getter named "get disposed"', function () {
        var d = Object.getOwnPropertyDescriptor(DS.prototype, 'disposed');
        var ad = Object.getOwnPropertyDescriptor(ADS.prototype, 'disposed');
        return typeof d.get === 'function' && d.set === undefined && d.get.name === 'get disposed' &&
            d.get.length === 0 && d.enumerable === false && d.configurable === true &&
            typeof ad.get === 'function' && ad.get.name === 'get disposed';
    });
    check('move transfers the backlog to a pending base-class stack', function () {
        var log = [], s = new DS();
        s.defer(function () { log.push('x'); });
        var t = s.move();
        var mid = s.disposed === true && t.disposed === false && log.length === 0;
        t.dispose();
        class Sub extends DS {}
        var movedBack = new Sub().move();
        return mid && log.join() === 'x' && t instanceof DS &&
            movedBack instanceof DS && !(movedBack instanceof Sub);
    });
    check('a subclass instance is an instance', function () {
        class Sub extends DS {}
        var inst = new Sub();
        return inst instanceof Sub && inst instanceof DS &&
            Object.getPrototypeOf(inst) === Sub.prototype && inst.disposed === false;
    });
    check('dispose and @@dispose are the same function; method lengths', function () {
        return DS.prototype[Symbol.dispose] === DS.prototype.dispose &&
            ADS.prototype[Symbol.asyncDispose] === ADS.prototype.disposeAsync &&
            DS.prototype.adopt.length === 2 && DS.prototype.defer.length === 1 &&
            DS.prototype.use.length === 1 && DS.prototype.move.length === 0 &&
            DS.prototype.dispose.length === 0 && ADS.prototype.disposeAsync.length === 0 &&
            ADS.prototype.adopt.length === 2;
    });
    check('disposing from inside a disposal is a TypeError, caught by the chain', function () {
        var s = new DS(), inner = '';
        s.defer(function () {
            try { s.dispose(); } catch (e) { inner = e.name; }
        });
        s.dispose();
        return inner === 'TypeError' && s.disposed === true;
    });

    window.__asyncAnswer = 'pending';
    (async function () {
        var asyncFailures = [], asyncChecks = 0;
        function acheck(name, fn) {
            asyncChecks++;
            return Promise.resolve().then(fn).then(function (ok) {
                if (ok !== true) asyncFailures.push(name);
            }, function (e) { asyncFailures.push(name + ': ' + (e && e.name)); });
        }
        var pending = [];
        pending.push(acheck('async disposal awaits each method in reverse order', async function () {
            var log = [], s = new ADS();
            s.defer(async function () { log.push('d1'); });
            s.use({ [Symbol.dispose]: function () { log.push('sync'); } });
            s.defer(function () { log.push('d2'); return Promise.resolve(); });
            var ret = await s.disposeAsync();
            return ret === undefined && log.join(';') === 'd2;sync;d1' && s.disposed === true;
        }));
        pending.push(acheck('async failures reject with the same chain', async function () {
            var e1 = new Error('1'), e2 = new Error('2'), s = new ADS(), caught;
            s.defer(function () { throw e1; });
            s.defer(async function () { throw e2; });
            try { await s.disposeAsync(); } catch (e) { caught = e; }
            return caught instanceof SE && caught.error === e1 && caught.suppressed === e2;
        }));
        pending.push(acheck('disposeAsync rejects rather than throws on a bad receiver', async function () {
            var caught;
            try { await ADS.prototype.disposeAsync.call({}); } catch (e) { caught = e; }
            return caught instanceof TypeError;
        }));
        pending.push(acheck('the async state is disposed before the first resource runs', async function () {
            var s = new ADS(), during, release;
            var gate = new Promise(function (resolve) { release = resolve; });
            s.defer(function () { during = s.disposed; return gate; });
            var p = s.disposeAsync();
            var atCall = s.disposed;
            release();
            await p;
            return atCall === true && during === true && s.disposed === true;
        }));
        pending.push(acheck('a second disposeAsync resolves undefined without re-running', async function () {
            var runs = 0, s = new ADS();
            s.defer(function () { runs++; });
            await s.disposeAsync();
            var again = await s.disposeAsync();
            return again === undefined && runs === 1;
        }));
        pending.push(acheck('an adopted callback answer is awaited', async function () {
            var log = [], s = new ADS();
            s.adopt('v', async function (v) { log.push('adopt:' + v); });
            s.defer(function () { log.push('after'); });
            await s.disposeAsync();
            return log.join(';') === 'after;adopt:v';
        }));
        pending.push(acheck('disposing only nullish values still takes its turn', async function () {
            var sequence = [], s = new ADS();
            s.use(null);
            await Promise.all([
                Promise.resolve().then(function () { return 0; })
                    .then(function () { sequence.push('job 1'); }),
                s.disposeAsync().then(function () { sequence.push('dispose'); }),
                Promise.resolve().then(function () { return 0; })
                    .then(function () { sequence.push('job 2'); }),
            ]);
            return sequence.join(',') === 'job 1,dispose,job 2';
        }));
        pending.push(acheck('async registration rules mirror the sync ones', async function () {
            var s = new ADS();
            var refused = throwsWith(function () { s.use({}); }, 'TypeError') &&
                throwsWith(function () { s.use({ [Symbol.asyncDispose]: null, [Symbol.dispose]: null }); }, 'TypeError') &&
                throwsWith(function () { s.adopt({}, 42); }, 'TypeError');
            s.defer(function () {});
            await s.disposeAsync();
            return refused && throwsWith(function () { s.defer(function () {}); }, 'ReferenceError');
        }));
        await Promise.all(pending);
        window.__asyncAnswer = asyncFailures.length ? asyncFailures.join('; ') : 'ok ' + asyncChecks;
    })();
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::fprintf(stderr, "sync: %s\n", answer.c_str());
    assert(answer.rfind("ok ", 0) == 0);

    const auto start = std::chrono::steady_clock::now();
    while (page.js.eval("window.__asyncAnswer").to_string() == "pending" &&
           std::chrono::steady_clock::now() - start < std::chrono::seconds(60)) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    const std::string async_answer = page.js.eval("window.__asyncAnswer").to_string();
    if (async_answer.rfind("ok ", 0) != 0) std::fprintf(stderr, "async: %s\n", async_answer.c_str());
    assert(async_answer.rfind("ok ", 0) == 0);
}
