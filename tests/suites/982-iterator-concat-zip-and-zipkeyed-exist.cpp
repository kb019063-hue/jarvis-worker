// Phase 982, finding 982: the joint-iteration statics Iterator.concat,
// Iterator.zip and Iterator.zipKeyed exist, with lazy concat sources, eager
// zip/zipKeyed setup, the three zip modes, and per-key zipKeyed padding.
TEST(iterator_concat_zip_and_zipkeyed_exist) {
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
            function descOf(o, k) { return Object.getOwnPropertyDescriptor(o, k); }

            check('typeof statics', () =>
                typeof Iterator.concat === 'function' &&
                typeof Iterator.zip === 'function' &&
                typeof Iterator.zipKeyed === 'function');
            check('names', () =>
                Iterator.concat.name === 'concat' &&
                Iterator.zip.name === 'zip' &&
                Iterator.zipKeyed.name === 'zipKeyed');
            check('lengths', () =>
                Iterator.concat.length === 0 &&
                Iterator.zip.length === 1 &&
                Iterator.zipKeyed.length === 1);
            check('prop-desc', () => {
                for (var k of ['concat', 'zip', 'zipKeyed']) {
                    var d = descOf(Iterator, k);
                    if (!(d.writable && !d.enumerable && d.configurable)) return false;
                }
                return true;
            });
            check('proto is Function.prototype', () =>
                Object.getPrototypeOf(Iterator.concat) === Function.prototype &&
                Object.getPrototypeOf(Iterator.zip) === Function.prototype &&
                Object.getPrototypeOf(Iterator.zipKeyed) === Function.prototype);
            check('non-constructible', () =>
                throwsKind(TypeError, () => new Iterator.concat()) &&
                throwsKind(TypeError, () => new Iterator.zip([])) &&
                throwsKind(TypeError, () => new Iterator.zipKeyed({})));
            check('results share %IteratorHelperPrototype%', () => {
                var hp = Object.getPrototypeOf([].values().map(v => v));
                var rs = [Iterator.concat(), Iterator.zip([]), Iterator.zipKeyed({})];
                return rs.every(r =>
                    r instanceof Iterator &&
                    Object.getPrototypeOf(r) === hp &&
                    r.next === hp.next && r.return === hp.return &&
                    Object.prototype.toString.call(r) === '[object Iterator Helper]');
            });

        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "982 shape failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 2. concat: laziness, order, forwarding, completion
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

            check('zero arguments', () => {
                var r = Iterator.concat().next();
                return r.done === true && r.value === undefined;
            });
            check('many sources incl. empty', () =>
                JSON.stringify(Iterator.concat([], [1], [2, 3], [4, 5, 6]).toArray()) === '[1,2,3,4,5,6]');
            check('sources open lazily in order', () => {
                var log = [];
                function src(name, vals) {
                    return { [Symbol.iterator]() { log.push(name); return vals.values(); } };
                }
                var it = Iterator.concat(src('a', [1]), src('b', [2]));
                if (log.length !== 0) return false;
                it.next();
                if (JSON.stringify(log) !== '["a"]') return false;
                it.next();
                return JSON.stringify(log) === '["a","b"]';
            });
            check('method read once at call time', () => {
                var gets = 0, calls = 0;
                var iterable = {};
                Object.defineProperty(iterable, Symbol.iterator, {
                    configurable: true,
                    get() { gets++; return function() { calls++; return [7].values(); }; }
                });
                var it = Iterator.concat(iterable);
                if (gets !== 1 || calls !== 0) return false;
                var vals = it.toArray();
                return gets === 1 && calls === 1 && JSON.stringify(vals) === '[7]';
            });
            check('call-time checks in order', () => {
                var seen = 0;
                var first = { get [Symbol.iterator]() { seen++; return function() { throw 1; }; } };
                var second = { get [Symbol.iterator]() { throw 'second touched'; } };
                var threw = throwsKind(TypeError, () => Iterator.concat(first, null, second));
                return threw && seen === 1;
            });
            check('non-object and bad-method args throw at call', () => {
                var bad = [undefined, null, true, 123, 's', Symbol()];
                for (var v of bad) {
                    if (!throwsKind(TypeError, () => Iterator.concat(v))) return false;
                }
                var badMethod = [{}, { [Symbol.iterator]: undefined }, { [Symbol.iterator]: null },
                                 { [Symbol.iterator]: 1 }, { [Symbol.iterator]: 'x' }];
                for (var v of badMethod) {
                    if (!throwsKind(TypeError, () => Iterator.concat(v))) return false;
                }
                return true;
            });
            check('non-object iterator throws at next, completes', () => {
                var it = Iterator.concat({ [Symbol.iterator]() { return 5; } });
                if (!throwsKind(TypeError, () => it.next())) return false;
                var r = it.next();
                return r.done === true && r.value === undefined;
            });
            check('step abrupt is not closed, completes', () => {
                var returns = 0;
                var it = Iterator.concat({ [Symbol.iterator]() {
                    return { next() { throw new Error('boom'); },
                             return() { returns++; return {}; } };
                } });
                if (!throwsKind(Error, () => it.next())) return false;
                if (returns !== 0) return false;
                var r = it.next();
                if (!(r.done === true && r.value === undefined)) return false;
                it.return();
                return returns === 0;
            });
            check('fresh result objects', () => {
                var inner = { done: false, value: 3 };
                var it = Iterator.concat({ [Symbol.iterator]() {
                    return { next() { return inner; } };
                } });
                var r = it.next();
                return r !== inner && r.done === false && r.value === 3;
            });
            check('return forwards once, ignores its argument', () => {
                var returns = 0;
                var it = Iterator.concat({ [Symbol.iterator]() {
                    return { next() { return { done: false, value: 1 }; },
                             return() { returns++; return { done: false, value: 'inner' }; } };
                } });
                it.next();
                var r = it.return('argument');
                if (!(r.done === true && r.value === undefined && returns === 1)) return false;
                it.return();
                return returns === 1;
            });
            check('return before start and after exhaustion forwards nothing', () => {
                function inner() {
                    return { next() { throw 'touched'; }, return() { throw 'touched'; } };
                }
                var it = Iterator.concat({ [Symbol.iterator]() { return inner(); } });
                it.return();
                var r = it.next();
                if (!(r.done === true && r.value === undefined)) return false;
                var it2 = Iterator.concat({ [Symbol.iterator]() {
                    var done = false;
                    return { next() { if (done) return { done: true }; done = true; return { done: true }; },
                             return() { throw 'touched'; } };
                } });
                it2.next();
                it2.return();
                return true;
            });
            check('reentrant next/return throw TypeError', () => {
                var it, it2;
                var a = { next() { it.next(); return { done: false }; } };
                it = Iterator.concat({ [Symbol.iterator]() { return a; } });
                if (!throwsKind(TypeError, () => it.next())) return false;
                var b = { next() { return { done: false }; },
                          return() { it2.return(); return {}; } };
                it2 = Iterator.concat({ [Symbol.iterator]() { return b; } });
                it2.next();
                return throwsKind(TypeError, () => it2.return());
            });

        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "982 concat failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 3. zip shortest: eager setup, reverse closes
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

            check('basic shortest', () =>
                JSON.stringify(Iterator.zip([[1, 2, 3], [4, 5]]).toArray()) === '[[1,4],[2,5]]');
            check('empty zip is done', () => {
                var r = Iterator.zip([]).next();
                return r.done === true && r.value === undefined;
            });
            check('result arrays are fresh packed arrays', () => {
                var it = Iterator.zip([[1, 2], [3, 4]]);
                var a = it.next().value, b = it.next().value;
                return a !== b && Array.isArray(a) &&
                    Object.getPrototypeOf(a) === Array.prototype &&
                    JSON.stringify(a) === '[1,3]' && JSON.stringify(b) === '[2,4]';
            });
            check('outer consumed eagerly at call time', () => {
                var log = [];
                var els = [[1], [2]].values();
                var outer = {
                    [Symbol.iterator]() { log.push('open'); return this; },
                    next() { log.push('step'); return els.next(); }
                };
                var it = Iterator.zip(outer);
                if (JSON.stringify(log) !== '["open","step","step","step"]') return false;
                return JSON.stringify(it.toArray()) === '[[1,2]]';
            });
            check('non-object iterables skips options', () => {
                var touched = false;
                var opts = { get mode() { touched = true; return 'longest'; } };
                var bad = [undefined, null, true, 123, 's', Symbol()];
                for (var v of bad) {
                    if (!throwsKind(TypeError, () => Iterator.zip(v, opts))) return false;
                }
                if (touched) return false;
                if (!throwsKind(TypeError, () => Iterator.zip())) return false;
                // A bare iterator without @@iterator is not valid outer input.
                if (!throwsKind(TypeError, () => Iterator.zip({ next() {}, return() {} }))) return false;
                return throwsKind(TypeError, () => Iterator.zip(Object.create(null)));
            });
            check('options read before outer opens, padding only for longest', () => {
                var log = [];
                var outer = {
                    [Symbol.iterator]() { log.push('open'); return [].values(); }
                };
                Iterator.zip(outer, { get mode() { log.push('mode'); return 'longest'; },
                                       get padding() { log.push('padding'); return []; } });
                if (JSON.stringify(log) !== '["mode","padding","open"]') return false;
                log.length = 0;
                Iterator.zip(outer, { get mode() { log.push('mode'); return 'shortest'; },
                                       get padding() { log.push('padding'); return []; } });
                return JSON.stringify(log) === '["mode","open"]';
            });
            check('shortest done closes the rest in reverse', () => {
                var log = [];
                function inner(name, vals) {
                    var i = 0;
                    return {
                        next() { return i < vals.length ?
                            { done: false, value: vals[i++] } : { done: true }; },
                        return() { log.push(name); return {}; }
                    };
                }
                var it = Iterator.zip([inner('a', [1]), inner('b', [2, 3]), inner('c', [4, 5])]);
                it.next();
                var r = it.next();
                if (!(r.done === true && r.value === undefined)) return false;
                return JSON.stringify(log) === '["c","b"]';
            });
            check('setup abrupt closes inners then outer', () => {
                var log = [];
                function inner(name) {
                    return { next() { return { done: false }; },
                             return() { log.push(name); throw new Error('ignored'); } };
                }
                var els = [inner('a'), inner('b'), 'boom'].values();
                var outer = {
                    [Symbol.iterator]() { return this; },
                    next() { return els.next(); },
                    return() { log.push('outer'); throw new Error('ignored'); }
                };
                var threw = false;
                try { Iterator.zip(outer); } catch (e) { threw = e instanceof TypeError; }
                return threw && JSON.stringify(log) === '["b","a","outer"]';
            });
            check('step abrupt skips the thrower and done inners', () => {
                var log = [];
                var boom = { next() { throw new Error('step'); }, return() { log.push('boom'); } };
                var second = { next() { log.push('second-next'); },
                               return() { log.push('second'); throw new Error('ignored'); } };
                var third = { next() { log.push('third-next'); },
                              return() { log.push('third'); throw new Error('ignored'); } };
                var it = Iterator.zip([boom, second, third]);
                var threw = false;
                try { it.next(); } catch (e) { threw = e.message === 'step'; }
                return threw && JSON.stringify(log) === '["third","second"]';
            });
            check('return closes all in reverse, first throw wins', () => {
                var log = [];
                function inner(name, err) {
                    return { next() { return { done: false, value: 1 }; },
                             return() { log.push(name); if (err) throw err; return {}; } };
                }
                var first = new Error('first'), second = new Error('second');
                var it = Iterator.zip([inner('a', second), inner('b', first), inner('c', null)]);
                it.next();
                var seen = null;
                try { it.return(); } catch (e) { seen = e; }
                return seen === first && JSON.stringify(log) === '["c","b","a"]';
            });
            check('string objects iterate as inners', () =>
                JSON.stringify(Iterator.zip([Object('ab'), Object('12')]).toArray()) ===
                '[["a","1"],["b","2"]]');

        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "982 zip-shortest failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 4. zip longest and strict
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

            check('longest pads with undefined by default', () =>
                JSON.stringify(Iterator.zip([[1], [2, 3]], { mode: 'longest' }).toArray()) ===
                '[[1,2],[null,3]]');
            check('longest positional padding', () =>
                JSON.stringify(Iterator.zip([[1, 2, 3], [4]], { mode: 'longest', padding: [10, 20] }).toArray()) ===
                '[[1,4],[2,20],[3,20]]');
            check('short padding leaves undefined', () =>
                JSON.stringify(Iterator.zip([[1, 2], [3, 4], [5, 6]], { mode: 'longest', padding: ['p'] }).toArray()) ===
                '[[1,3,5],[2,4,6]]');
            check('exhausted inners are not stepped again', () => {
                var log = [];
                function inner(name, vals) {
                    var i = 0;
                    return {
                        next() { log.push(name);
                            return i < vals.length ?
                                { done: false, value: vals[i++] } : { done: true }; }
                    };
                }
                var it = Iterator.zip([inner('a', [1]), inner('b', [2, 3])], { mode: 'longest' });
                it.next(); it.next();
                var r = it.next();
                return r.done === true && JSON.stringify(log) === '["a","b","a","b","b"]';
            });
            check('long padding is closed after filling every slot', () => {
                var log = [];
                var i = 0;
                var padding = {
                    [Symbol.iterator]() { return this; },
                    next() { log.push('next'); return { done: false, value: 100 + (i++) }; },
                    return() { log.push('return'); return {}; }
                };
                var it = Iterator.zip([[1], [2]], { mode: 'longest', padding });
                if (JSON.stringify(log) !== '["next","next","return"]') return false;
                return JSON.stringify(it.toArray()) === '[[1,2]]';
            });
            check('padding abrupt closes inners, never the padding', () => {
                var log = [];
                function inner(name) {
                    return { next() { return { done: false }; },
                             return() { log.push(name); throw new Error('ignored'); } };
                }
                var padding = {
                    [Symbol.iterator]() { return this; },
                    next() { throw new Error('pad'); },
                    return() { log.push('pad-return'); }
                };
                var threw = false;
                try { Iterator.zip([inner('a'), inner('b')], { mode: 'longest', padding }); }
                catch (e) { threw = e.message === 'pad'; }
                return threw && JSON.stringify(log) === '["b","a"]';
            });
            check('strict equal lengths complete', () =>
                JSON.stringify(Iterator.zip([[1, 2], [3, 4]], { mode: 'strict' }).toArray()) ===
                '[[1,3],[2,4]]' && Iterator.zip([], { mode: 'strict' }).next().done === true);
            check('strict mismatch throws and closes all but done', () => {
                var log = [];
                function inner(name, vals) {
                    var i = 0;
                    return {
                        next() { log.push(name + '-next');
                            return i < vals.length ?
                                { done: false, value: vals[i++] } : { done: true }; },
                        return() { log.push(name); return {}; }
                    };
                }
                var it = Iterator.zip([inner('a', [1]), inner('b', [2, 3]), inner('c', [4, 5])],
                                      { mode: 'strict' });
                it.next();
                if (!throwsKind(TypeError, () => it.next())) return false;
                return JSON.stringify(log) === '["a-next","b-next","c-next","a-next","b-next","c","b"]';
            });
            check('strict stops stepping at the mismatch', () => {
                var stepped = [];
                function inner(name, done) {
                    return {
                        next() { stepped.push(name); return { done }; },
                        return() { return {}; }
                    };
                }
                var it = Iterator.zip([inner('a', true), inner('b', true), inner('c', false), inner('d', false)],
                                      { mode: 'strict' });
                if (!throwsKind(TypeError, () => it.next())) return false;
                return JSON.stringify(stepped) === '["a","b","c"]';
            });
            check('mode must be an exact string', () => {
                var badModes = [null, false, '', 'short', 'loose', 123, {}, new String('shortest')];
                for (var m of badModes) {
                    if (!throwsKind(TypeError, () => Iterator.zip([], { mode: m }))) return false;
                }
                var badOpts = [null, true, '', 0, Symbol()];
                for (var o of badOpts) {
                    if (!throwsKind(TypeError, () => Iterator.zip([], o))) return false;
                }
                var badPad = [null, false, '', 123, Symbol()];
                for (var p of badPad) {
                    if (!throwsKind(TypeError, () => Iterator.zip([], { mode: 'longest', padding: p })))
                        return false;
                }
                // Invalid padding is fine when the mode is not longest.
                for (var p of badPad) {
                    Iterator.zip([], { padding: p });
                    Iterator.zip([], { mode: 'shortest', padding: p });
                }
                // Invalid mode never reads padding.
                var opts = { mode: 'bogus', get padding() { throw 'touched'; } };
                return throwsKind(TypeError, () => Iterator.zip([], opts));
            });

        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "982 zip-modes failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 5. zipKeyed: results, keys, per-key padding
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

            check('basic keyed zipping', () => {
                var rows = Iterator.zipKeyed({ a: [1, 2], b: [3] }).toArray();
                return rows.length === 1 && rows[0].a === 1 && rows[0].b === 3;
            });
            check('results are fresh null-prototype objects', () => {
                var it = Iterator.zipKeyed({ a: [1, 2], b: [3, 4] });
                var r1 = it.next().value, r2 = it.next().value;
                if (r1 === r2) return false;
                if (Object.getPrototypeOf(r1) !== null) return false;
                if (!Object.isExtensible(r1)) return false;
                if (JSON.stringify(Reflect.ownKeys(r1)) !== '["a","b"]') return false;
                var d = Object.getOwnPropertyDescriptor(r1, 'a');
                return d.writable && d.enumerable && d.configurable && d.value === 1 &&
                    r2.a === 2 && r2.b === 4;
            });
            check('undefined values are skipped entirely', () => {
                var rows = Iterator.zipKeyed({ a: ['A'], b: undefined, c: ['C'] }).toArray();
                return rows.length === 1 && ('b' in rows[0]) === false &&
                    rows[0].a === 'A' && rows[0].c === 'C';
            });
            check('symbol and index keys keep own-keys order', () => {
                var s = Symbol('s');
                var rows = Iterator.zipKeyed({ [s]: ['S'], b: ['B'], 5: ['I'] }).toArray();
                var keys = Reflect.ownKeys(rows[0]);
                return keys.length === 3 && keys[0] === '5' && keys[1] === 'b' && keys[2] === s &&
                    rows[0][s] === 'S';
            });
            check('arrays work as the iterables object', () => {
                var rows = Iterator.zipKeyed([[1, 2], [3, 4]]).toArray();
                return rows.length === 2 && rows[0][0] === 1 && rows[0][1] === 3 &&
                    rows[1][0] === 2 && rows[1][1] === 4 &&
                    Object.getPrototypeOf(rows[0]) === null;
            });
            check('deleted keys skipped, added keys not visited', () => {
                var log = [];
                var iterables = {
                    get a() { log.push('a'); delete iterables.b; return []; },
                    get b() { log.push('b'); return []; },
                    get c() { log.push('c'); iterables.d = []; return []; }
                };
                Iterator.zipKeyed(iterables);
                return JSON.stringify(log) === '["a","c"]';
            });
            check('enumerability re-examined at visit time', () => {
                var log = [];
                var iterables = Object.create(null, {
                    a: { enumerable: false, get() { throw 'get a'; } },
                    b: { enumerable: true,
                         get() { log.push('b');
                                 Object.defineProperty(iterables, 'c', { enumerable: false });
                                 return ['B']; } },
                    c: { enumerable: true, configurable: true, get() { throw 'get c'; } },
                    d: { enumerable: true,
                         get() { log.push('d');
                                 Object.defineProperty(iterables, 'e', { enumerable: true });
                                 return ['D']; } },
                    e: { enumerable: false, configurable: true,
                         get() { log.push('e'); return ['E']; } }
                });
                var rows = Iterator.zipKeyed(iterables).toArray();
                return JSON.stringify(log) === '["b","d","e"]' &&
                    JSON.stringify(Object.keys(rows[0])) === '["b","d","e"]';
            });
            check('inherited properties ignored', () => {
                var rows = Iterator.zipKeyed({ __proto__: { a: ['X'] }, b: ['B'] }).toArray();
                return rows.length === 1 && ('a' in rows[0]) === false && rows[0].b === 'B';
            });
            check('padding is one cached Get per opened key', () => {
                var gets = [];
                var padding = { get a() { gets.push('a'); return 'PA'; },
                                get b() { gets.push('b'); return 'PB'; } };
                var it = Iterator.zipKeyed({ a: [1], b: [2, 3], c: undefined },
                                           { mode: 'longest', padding });
                if (JSON.stringify(gets) !== '["a","b"]') return false;
                var rows = it.toArray();
                if (JSON.stringify(gets) !== '["a","b"]') return false;
                return rows.length === 2 && rows[1].a === 'PA' && rows[1].b === 3 &&
                    ('c' in rows[1]) === false;
            });
            check('longest keeps every key present', () => {
                var rows = Iterator.zipKeyed({ a: [1], b: [2, 3] }, { mode: 'longest' }).toArray();
                return rows.length === 2 && JSON.stringify(Object.keys(rows[1])) === '["a","b"]' &&
                    rows[1].a === undefined && rows[1].b === 3;
            });
            check('get abrupt closes opened inners in reverse', () => {
                var log = [];
                function inner(name) {
                    return { next() { return { done: false }; },
                             return() { log.push(name); throw new Error('ignored'); } };
                }
                var threw = false;
                try {
                    Iterator.zipKeyed({ a: inner('a'), b: inner('b'),
                                        get c() { throw new Error('get'); } });
                } catch (e) { threw = e.message === 'get'; }
                return threw && JSON.stringify(log) === '["b","a"]';
            });
            check('keyed options mirror zip', () => {
                var bad = [null, true, 123, Symbol()];
                for (var v of bad) {
                    if (!throwsKind(TypeError, () => Iterator.zipKeyed({}, v))) return false;
                    if (!throwsKind(TypeError, () => Iterator.zipKeyed({}, { mode: 'longest', padding: v })))
                        return false;
                }
                return throwsKind(TypeError, () => Iterator.zipKeyed(5)) &&
                    throwsKind(TypeError, () => Iterator.zipKeyed({}, { mode: 'bogus' }));
            });

        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "982 zipkeyed failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 6. Close states: start-completes-first, yield-runs-executing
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

            check('start-close answers done to reentrant next/return', () => {
                var calls = 0;
                var it;
                var underlying = {
                    next() { throw 'touched'; },
                    return() {
                        calls++;
                        var n = it.next(), r = it.return();
                        if (!(n.done === true && n.value === undefined)) return false;
                        if (!(r.done === true && r.value === undefined)) return false;
                        return {};
                    }
                };
                it = Iterator.zip([underlying]);
                var out = it.return();
                return calls === 1 && out.done === true && out.value === undefined;
            });
            check('yield-close throws on reentrant next/return', () => {
                var calls = 0;
                var it;
                var underlying = {
                    next() { return { done: false, value: 9 }; },
                    return() {
                        calls++;
                        if (!throwsKind(TypeError, () => it.next())) return false;
                        if (!throwsKind(TypeError, () => it.return())) return false;
                        return {};
                    }
                };
                it = Iterator.zip([underlying]);
                var first = it.next();
                if (!(first.done === false && JSON.stringify(first.value) === '[9]')) return false;
                var out = it.return();
                return calls === 1 && out.done === true && out.value === undefined;
            });
            check('keyed longest return skips exhausted inners', () => {
                var log = [];
                function inner(name, vals) {
                    var i = 0;
                    return {
                        next() { return i < vals.length ?
                            { done: false, value: vals[i++] } : { done: true }; },
                        return() { log.push(name); return {}; }
                    };
                }
                var it = Iterator.zipKeyed({ a: inner('a', [1]), b: inner('b', [2, 3]) },
                                           { mode: 'longest' });
                it.next(); it.next();
                var out = it.return();
                return out.done === true && JSON.stringify(log) === '["b"]';
            });

        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "982 close-states failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 7. GC cycle reclamation over the joint-iteration helpers
    // ------------------------------------------------------------------
    auto alive_now = []() {
        return Heap::default_heap().collect_garbage({}).alive_cells;
    };
    alive_now();
    const size_t baseline = alive_now();
    {
        JsInterpreter js;
        js.eval(R"JS(
            for (var i = 0; i < 2000; i++) {
                var target = {
                    next() { return { value: target, done: false }; },
                    return() { return { value: cat, done: true }; }
                };
                var src = { [Symbol.iterator]() { return target; } };
                src.owner = target;
                var cat = Iterator.concat(src, src);
                var zip = Iterator.zip([target, target]);
                var keyed = Iterator.zipKeyed({ a: target, b: target },
                                              { mode: 'longest', padding: { a: cat, b: zip } });
                cat.self = cat;
                zip.self = zip;
                keyed.self = keyed;
                if (i % 2 === 0) {
                    cat.next();
                    zip.next();
                    keyed.next();
                    if (i % 4 === 0) {
                        cat.return();
                        zip.return();
                        keyed.return();
                    }
                }
            }
        )JS");
    }
    const size_t after = alive_now();
    if (after != baseline) {
        std::cerr << "Joint-iteration cycle delta: baseline=" << baseline << " after=" << after << "\n";
    }
    assert(after == baseline);
}
