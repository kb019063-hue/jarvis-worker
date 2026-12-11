// Phase 1013, finding 1013: Iterator.prototype.chunks and
// Iterator.prototype.windows exist, grouping the underlying iterator's values
// into fresh arrays — disjoint chunks (with a partial tail) and sliding
// windows (only-full by default, allow-partial on request).
TEST(iterator_windows_and_chunks_exist) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. Shape: names, lengths, descriptors, helper results
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try {
                    fn();
                    return false;
                } catch (e) {
                    return e instanceof Ctor;
                }
            }
            function* g() { yield 0; yield 1; yield 2; }

            check('typeof methods', () =>
                typeof Iterator.prototype.chunks === 'function' &&
                typeof Iterator.prototype.windows === 'function');
            check('names', () =>
                Iterator.prototype.chunks.name === 'chunks' &&
                Iterator.prototype.windows.name === 'windows');
            check('lengths', () =>
                Iterator.prototype.chunks.length === 1 &&
                Iterator.prototype.windows.length === 1);
            check('prop-desc', () => {
                for (var k of ['chunks', 'windows']) {
                    var d = Object.getOwnPropertyDescriptor(Iterator.prototype, k);
                    if (!(d.writable && !d.enumerable && d.configurable)) return false;
                }
                return true;
            });
            check('proto is Function.prototype', () =>
                Object.getPrototypeOf(Iterator.prototype.chunks) === Function.prototype &&
                Object.getPrototypeOf(Iterator.prototype.windows) === Function.prototype);
            check('non-constructible', () =>
                throwsKind(TypeError, () => new Iterator.prototype.chunks(1)) &&
                throwsKind(TypeError, () => new Iterator.prototype.windows(1)));
            check('results share %IteratorHelperPrototype%', () => {
                var hp = Object.getPrototypeOf([].values().map(v => v));
                var rs = [g().chunks(2), g().windows(2)];
                return rs.every(r =>
                    r instanceof Iterator &&
                    Object.getPrototypeOf(r) === hp &&
                    r.next === hp.next && r.return === hp.return &&
                    Object.prototype.toString.call(r) === '[object Iterator Helper]');
            });
            check('this non-object throws TypeError', () =>
                throwsKind(TypeError, () => Iterator.prototype.chunks.call(null, 1)) &&
                throwsKind(TypeError, () => Iterator.prototype.windows.call(42, 1)));
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1013 shape failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 2. chunks: grouping, partial tail, distinct arrays
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function* g6() { for (var i = 0; i < 6; ++i) yield i; }
            function* empty() {}
            function eq(a, b) {
                return a.length === b.length && a.every((v, i) => v === b[i]);
            }

            check('even split', () => {
                var cs = Array.from(g6().chunks(2));
                return cs.length === 3 && eq(cs[0], [0, 1]) && eq(cs[1], [2, 3]) && eq(cs[2], [4, 5]);
            });
            check('partial tail', () => {
                var cs = Array.from(g6().chunks(4));
                return cs.length === 2 && eq(cs[0], [0, 1, 2, 3]) && eq(cs[1], [4, 5]);
            });
            check('empty yields nothing', () => Array.from(empty().chunks(2)).length === 0);
            check('size 1', () => {
                var cs = Array.from(g6().chunks(1));
                return cs.length === 6 && cs.every((c, i) => eq(c, [i]));
            });
            check('chunks are distinct Arrays', () => {
                var cs = Array.from(g6().chunks(2));
                return cs.every(c => Array.isArray(c)) && cs[0] !== cs[1] && cs[1] !== cs[2];
            });
            check('done result shape', () => {
                var it = g6().chunks(2);
                it.next(); it.next(); it.next();
                var r = it.next();
                return r.done === true && r.value === undefined;
            });
            check('underlying advanced in parallel', () => {
                var it = g6();
                var ch = it.chunks(2);
                return eq(ch.next().value, [0, 1]) && it.next().value === 2 && eq(ch.next().value, [3, 4]);
            });
            check('underlying closed in parallel', () => {
                var it = g6();
                var ch = it.chunks(2);
                it.return();
                var r = ch.next();
                return r.done === true && r.value === undefined;
            });
            check('next read once, stepped per value plus done', () => {
                var gets = 0, calls = 0;
                var inner = g6();
                var o = { get next() { ++gets; return () => { ++calls; return inner.next(); }; } };
                for (var v of Iterator.prototype.chunks.call(o, 2));
                return gets === 1 && calls === 7;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1013 chunks failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 3. windows: sliding, undersized modes, distinct arrays
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function* g6() { for (var i = 0; i < 6; ++i) yield i; }
            function* empty() {}
            function eq(a, b) {
                return a.length === b.length && a.every((v, i) => v === b[i]);
            }

            check('sliding size 2', () => {
                var ws = Array.from(g6().windows(2));
                return ws.length === 5 && eq(ws[0], [0, 1]) && eq(ws[4], [4, 5]);
            });
            check('sliding size 3', () => {
                var ws = Array.from(g6().windows(3));
                return ws.length === 4 && eq(ws[0], [0, 1, 2]) && eq(ws[3], [3, 4, 5]);
            });
            check('size 1', () => {
                var ws = Array.from(g6().windows(1));
                return ws.length === 6 && ws.every((w, i) => eq(w, [i]));
            });
            check('oversized only-full yields nothing', () =>
                Array.from(g6().windows(100)).length === 0 &&
                Array.from(g6().windows(100, undefined)).length === 0 &&
                Array.from(g6().windows(100, 'only-full')).length === 0);
            check('oversized allow-partial yields the whole run', () => {
                var ws = Array.from(g6().windows(100, 'allow-partial'));
                return ws.length === 1 && eq(ws[0], [0, 1, 2, 3, 4, 5]);
            });
            check('empty yields nothing in every mode', () =>
                Array.from(empty().windows(2)).length === 0 &&
                Array.from(empty().windows(2, 'only-full')).length === 0 &&
                Array.from(empty().windows(2, 'allow-partial')).length === 0);
            check('no trailing partial once full windows flowed', () =>
                Array.from(g6().windows(2, 'allow-partial')).length === 5);
            check('windows are distinct Arrays', () => {
                var ws = Array.from(g6().windows(2));
                return ws.every(w => Array.isArray(w)) && ws[0] !== ws[1] && ws[1] !== ws[2];
            });
            check('buffer keeps sliding under the copies', () => {
                var it = g6().windows(2);
                var a = it.next().value, b = it.next().value;
                return eq(a, [0, 1]) && eq(b, [1, 2]);
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1013 windows failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 4. Argument validation: no coercion, ranges, effect order, closing
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try {
                    fn();
                    return false;
                } catch (e) {
                    return e instanceof Ctor;
                }
            }
            function* g() { yield 0; }

            check('non-number sizes are TypeError', () => {
                var bad = [undefined, '1', true, null, {}, [2]];
                return bad.every(v =>
                    throwsKind(TypeError, () => g().chunks(v)) &&
                    throwsKind(TypeError, () => g().windows(v)));
            });
            check('non-integral numbers are TypeError', () => {
                var bad = [NaN, 0.5, 1.5, Infinity, -Infinity];
                return bad.every(v =>
                    throwsKind(TypeError, () => g().chunks(v)) &&
                    throwsKind(TypeError, () => g().windows(v)));
            });
            check('out-of-range sizes are RangeError', () => {
                var bad = [0, -0, -1, 2 ** 32, 2 ** 53];
                return bad.every(v =>
                    throwsKind(RangeError, () => g().chunks(v)) &&
                    throwsKind(RangeError, () => g().windows(v)));
            });
            check('boundary sizes pass', () => {
                g().chunks(1); g().chunks(2 ** 32 - 1);
                g().windows(1); g().windows(2 ** 32 - 1);
                return true;
            });
            check('no valueOf/toString coercion', () => {
                var vCalled = false, sCalled = false;
                var v = { valueOf() { vCalled = true; return 2; } };
                var s = { toString() { sCalled = true; return '2'; } };
                var ok = throwsKind(TypeError, () => g().chunks(v)) &&
                    throwsKind(TypeError, () => g().chunks(s)) &&
                    throwsKind(TypeError, () => g().windows(v)) &&
                    throwsKind(TypeError, () => g().windows(s));
                return ok && !vCalled && !sCalled;
            });
            check('bad undersized is TypeError', () => {
                var bad = [null, '', 'x', 0, true, false, {}];
                return bad.every(v => throwsKind(TypeError, () => g().windows(1, v)));
            });
            check('effect order: this, size, undersized, next', () => {
                var effects = [];
                var o = {
                    get next() {
                        effects.push('get next');
                        return () => ({ done: true, value: undefined });
                    }
                };
                if (!throwsKind(TypeError, () => Iterator.prototype.chunks.call(null, 0))) return false;
                if (!throwsKind(RangeError, () => Iterator.prototype.chunks.call(o, 0))) return false;
                if (!throwsKind(RangeError, () => Iterator.prototype.windows.call(o, 0, 'bad'))) return false;
                if (!throwsKind(TypeError, () => Iterator.prototype.windows.call(o, 1, 'bad'))) return false;
                if (effects.length !== 0) return false;
                Iterator.prototype.windows.call(o, 1);
                return effects.length === 1;
            });
            check('validation failure closes the underlying', () => {
                var closed = false;
                function closable() {
                    return {
                        __proto__: Iterator.prototype,
                        get next() { throw new Error('next should not be read'); },
                        return() { closed = true; return {}; }
                    };
                }
                closed = false;
                if (!throwsKind(TypeError, () => closable().chunks()) || !closed) return false;
                closed = false;
                if (!throwsKind(RangeError, () => closable().chunks(0)) || !closed) return false;
                closed = false;
                if (!throwsKind(TypeError, () => closable().windows(1, 'bad')) || !closed) return false;
                return true;
            });
            check('close error is masked by the validation error', () => {
                var gets = 0;
                var c = {
                    __proto__: Iterator.prototype,
                    get next() { throw new Error('next should not be read'); },
                    get return() { ++gets; throw new Error('masked'); }
                };
                return throwsKind(RangeError, () => c.chunks(0)) && gets === 1;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1013 validation failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 5. Completion: forwarding, exhaustion, abrupt steps, reentrancy
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function* g3() { yield 0; yield 1; yield 2; }

            check('return forwards once', () => {
                var count = 0;
                class T extends Iterator {
                    next() { return { done: false, value: 1 }; }
                    return() { ++count; return {}; }
                }
                for (var m of ['chunks', 'windows']) {
                    count = 0;
                    var it = new T()[m](2);
                    it.return(); it.return();
                    if (count !== 1) return false;
                }
                return true;
            });
            check('natural exhaustion never calls return', () => {
                class T extends Iterator {
                    get next() {
                        var n = g3();
                        return () => n.next();
                    }
                    return() { throw new Error('must not close'); }
                }
                for (var m of ['chunks', 'windows']) {
                    var it = new T()[m](2);
                    it.next(); it.next();
                    var r = it.next();
                    if (!(r.done === true && r.value === undefined)) return false;
                }
                return true;
            });
            check('return not forwarded after exhaustion', () => {
                class T extends Iterator {
                    next() { return { done: true, value: undefined }; }
                    return() { throw new Error('must not forward'); }
                }
                for (var m of ['chunks', 'windows']) {
                    var it = new T()[m](1);
                    it.next();
                    it.return();
                }
                return true;
            });
            check('throwing step completes without closing', () => {
                var nextCalls = 0, returnCalls = 0;
                class T extends Iterator {
                    next() { ++nextCalls; throw new Error('boom'); }
                    return() { ++returnCalls; return {}; }
                }
                for (var m of ['chunks', 'windows']) {
                    nextCalls = 0; returnCalls = 0;
                    var it = new T()[m](1);
                    try { it.next(); return false; } catch (e) { if (e.message !== 'boom') return false; }
                    var r = it.next();
                    if (!(r.done === true && r.value === undefined)) return false;
                    if (nextCalls !== 1 || returnCalls !== 0) return false;
                    it.return();
                    if (returnCalls !== 0) return false;
                }
                return true;
            });
            check('reentrant next is TypeError', () => {
                var loops = 0, it;
                var o = {
                    get next() {
                        return () => { ++loops; it.next(); return { done: false, value: 0 }; };
                    }
                };
                for (var m of ['chunks', 'windows']) {
                    loops = 0;
                    it = Iterator.prototype[m].call(o, 1);
                    try { it.next(); return false; } catch (e) { if (!(e instanceof TypeError)) return false; }
                    if (loops !== 1) return false;
                }
                return true;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1013 completion failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
