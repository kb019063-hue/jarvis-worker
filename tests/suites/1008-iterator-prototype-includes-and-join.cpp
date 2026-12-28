// Phase 1008, finding 1008: Iterator.prototype.includes and Iterator.prototype.join.
TEST(iterator_prototype_includes_and_join) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. Shape: names, lengths, descriptors, prototypes, non-constructible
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

            check('typeof methods', () =>
                typeof Iterator.prototype.includes === 'function' &&
                typeof Iterator.prototype.join === 'function');
            check('names and lengths', () =>
                Iterator.prototype.includes.name === 'includes' &&
                Iterator.prototype.includes.length === 1 &&
                Iterator.prototype.join.name === 'join' &&
                Iterator.prototype.join.length === 1);
            check('method descriptors on Iterator.prototype', () => {
                for (var k of ['includes', 'join']) {
                    var d = Object.getOwnPropertyDescriptor(Iterator.prototype, k);
                    if (!(d && d.writable && !d.enumerable && d.configurable)) return false;
                    var ld = Object.getOwnPropertyDescriptor(Iterator.prototype[k], 'length');
                    var nd = Object.getOwnPropertyDescriptor(Iterator.prototype[k], 'name');
                    if (!ld || ld.writable || ld.enumerable || !ld.configurable) return false;
                    if (!nd || nd.writable || nd.enumerable || !nd.configurable) return false;
                }
                return true;
            });
            check('Function.prototype inheritance and non-constructible', () =>
                Object.getPrototypeOf(Iterator.prototype.includes) === Function.prototype &&
                Object.getPrototypeOf(Iterator.prototype.join) === Function.prototype &&
                throwsKind(TypeError, () => new Iterator.prototype.includes(0)) &&
                throwsKind(TypeError, () => new Iterator.prototype.join(',')) &&
                throwsKind(TypeError, () => new ([].values().includes)(0)) &&
                throwsKind(TypeError, () => new ([].values().join)()));
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1008 shape failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 2. Iterator.prototype.includes semantics and close invariants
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

            check('basic matches, misses, and SameValueZero', () =>
                [3, 6, 9].values().includes(3) === true &&
                [3, 6, 9].values().includes(9) === true &&
                [3, 6, 9].values().includes(4) === false &&
                [].values().includes(undefined) === false &&
                [NaN].values().includes(NaN) === true &&
                [-0].values().includes(+0) === true &&
                [+0].values().includes(-0) === true);

            check('object and symbol identity without coercion', () => {
                var bomb = {
                    get toString() { throw new Error('boom'); },
                    get valueOf() { throw new Error('boom'); }
                };
                var sym = Symbol('x');
                return [bomb, sym].values().includes(bomb) === true &&
                    [bomb, sym].values().includes({}) === false &&
                    [bomb, sym].values().includes(sym) === true &&
                    [bomb, sym].values().includes(Symbol('x')) === false;
            });

            check('non-object receiver throws before property lookup or validation', () => {
                for (var bad of [undefined, null, false, 0, '', Symbol()]) {
                    if (!throwsKind(TypeError, () => Iterator.prototype.includes.call(bad, 0, 'bad'))) {
                        return false;
                    }
                }
                return true;
            });

            check('skippedElements skips leading items, supports -0, 0, MAX_SAFE_INTEGER, +Infinity', () => {
                var infReturnCalls = 0;
                var infIter = {
                    __proto__: Iterator.prototype,
                    i: 0,
                    next() {
                        ++this.i;
                        return this.i <= 3 ? { done: false, value: this.i } : { done: true, value: undefined };
                    },
                    return() { ++infReturnCalls; return {}; }
                };
                return [1, 2, 1, 3].values().includes(1, undefined) === true &&
                    [1, 2, 1, 3].values().includes(1, -0) === true &&
                    [1, 2, 3].values().includes(1, 1) === false &&
                    [1, 2, 3].values().includes(3, 2) === true &&
                    [1, 2, 3].values().includes(3, 3) === false &&
                    [1, 2, 3].values().includes(1, Number.MAX_SAFE_INTEGER) === false &&
                    infIter.includes(1, Infinity) === false &&
                    infReturnCalls === 0;
            });

            check('invalid skippedElements closes underlying BEFORE get next and original error wins', () => {
                var typeCases = [null, true, false, '1', '0', {}, [], Symbol(), new Number(0), NaN, 0.5, -0.5];
                for (var bad of typeCases) {
                    var trace = [];
                    var it = {
                        __proto__: Iterator.prototype,
                        get next() { trace.push('next'); return () => ({ done: true, value: undefined }); },
                        return() { trace.push('return'); throw new SyntaxError('swallowed'); }
                    };
                    if (!throwsKind(TypeError, () => it.includes(0, bad))) return false;
                    if (trace.join(',') !== 'return') return false;
                }
                var rangeCases = [-1, -100, -Infinity, Number.MAX_SAFE_INTEGER + 1, Number.MAX_VALUE];
                for (var outOfRange of rangeCases) {
                    var trace2 = [];
                    var it2 = {
                        __proto__: Iterator.prototype,
                        get next() { trace2.push('next'); return () => ({ done: true, value: undefined }); },
                        get return() { trace2.push('getReturn'); throw new SyntaxError('swallowed'); }
                    };
                    if (!throwsKind(RangeError, () => it2.includes(0, outOfRange))) return false;
                    if (trace2.join(',') !== 'getReturn') return false;
                }
                return true;
            });

            check('closes on match (propagating return errors) and not on exhaustion or step errors', () => {
                var closed = 0, pulled = 0;
                var matchIter = {
                    __proto__: Iterator.prototype,
                    next() { ++pulled; return { done: false, value: pulled }; },
                    return() { ++closed; return {}; }
                };
                if (matchIter.includes(4) !== true || pulled !== 4 || closed !== 1) return false;

                var badReturnIter = {
                    __proto__: Iterator.prototype,
                    next() { return { done: false, value: 0 }; },
                    return() { return 42; }
                };
                if (!throwsKind(TypeError, () => badReturnIter.includes(0))) return false;

                var exhaustIter = {
                    __proto__: Iterator.prototype,
                    i: 0,
                    next() { return ++this.i === 1 ? { done: false, value: 1 } : { done: true, value: undefined }; },
                    get return() { throw new Error('should not read return'); }
                };
                if (exhaustIter.includes(9) !== false) return false;

                var stepThrowIter = {
                    __proto__: Iterator.prototype,
                    next() { throw new URIError('step'); },
                    get return() { throw new Error('should not close'); }
                };
                if (!throwsKind(URIError, () => stepThrowIter.includes(0))) return false;

                function* inf() { for (var k = 0; ; ++k) yield k; }
                return inf().includes(50) === true;
            });

            check('works on plain iterator objects via .call()', () => {
                var count = 3;
                var plain = {
                    next() { return --count >= 0 ? { done: false, value: count } : { done: true, value: undefined }; }
                };
                return Iterator.prototype.includes.call(plain, 1) === true;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1008 includes failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 3. Iterator.prototype.join semantics, order, and surrogate joining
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

            check('basic joining, empty, single, undefined/null separators, nullish items', () =>
                [].values().join() === '' &&
                [].values().join('--') === '' &&
                [42].values().join('--') === '42' &&
                ['a', 'b', 'c'].values().join() === 'a,b,c' &&
                ['a', 'b', 'c'].values().join(undefined) === 'a,b,c' &&
                ['a', 'b', 'c'].values().join(null) === 'anullbnullc' &&
                ['a', 'b', 'c'].values().join('') === 'abc' &&
                [1, null, undefined, 2].values().join() === '1,,,2' &&
                [null, undefined].values().join('::') === '::');

            check('non-object receiver throws before separator coercion or next lookup', () => {
                var touched = false;
                var sep = { toString() { touched = true; return ','; } };
                for (var bad of [undefined, null, true, 0, '', Symbol()]) {
                    if (!throwsKind(TypeError, () => Iterator.prototype.join.call(bad, sep))) return false;
                }
                return touched === false;
            });

            check('separator coerced before next lookup and closes receiver on throw', () => {
                var trace = [];
                var okIter = {
                    __proto__: Iterator.prototype,
                    i: 0,
                    get next() {
                        trace.push('getNext');
                        return () => ++this.i <= 2 ? { done: false, value: 'v' + this.i } : { done: true, value: undefined };
                    },
                    get return() { trace.push('getReturn'); return () => ({}); }
                };
                var sep = { toString() { trace.push('sepToString'); return '|'; } };
                if (okIter.join(sep) !== 'v1|v2') return false;
                if (trace.join(',') !== 'sepToString,getNext') return false;

                var errTrace = [];
                var errIter = {
                    __proto__: Iterator.prototype,
                    get next() { errTrace.push('getNext'); return () => ({ done: true, value: undefined }); },
                    return() { errTrace.push('return'); throw new SyntaxError('swallowed'); }
                };
                if (!throwsKind(URIError, () => errIter.join({ toString() { errTrace.push('sep'); throw new URIError('bad sep'); } }))) {
                    return false;
                }
                if (errTrace.join(',') !== 'sep,return') return false;

                var symTrace = [];
                var symIter = {
                    __proto__: Iterator.prototype,
                    return() { symTrace.push('return'); return {}; }
                };
                return throwsKind(TypeError, () => symIter.join(Symbol())) && symTrace.join(',') === 'return';
            });

            check('value coercion throw closes iterator and iterator step failures do not', () => {
                var valTrace = [];
                var i = 0;
                var badValIter = {
                    __proto__: Iterator.prototype,
                    next() {
                        ++i;
                        if (i === 1) return { done: false, value: 'ok' };
                        return { done: false, value: { toString() { valTrace.push('val'); throw new RangeError('bad val'); } } };
                    },
                    return() { valTrace.push('return'); throw new Error('ignored'); }
                };
                if (!throwsKind(RangeError, () => badValIter.join(','))) return false;
                if (valTrace.join(',') !== 'val,return') return false;

                var symValClosed = false;
                var symValIter = {
                    __proto__: Iterator.prototype,
                    k: 0,
                    next() { return ++this.k === 1 ? { done: false, value: Symbol() } : { done: true, value: undefined }; },
                    return() { symValClosed = true; return {}; }
                };
                if (!throwsKind(TypeError, () => symValIter.join()) || !symValClosed) return false;

                var badNextIter = {
                    __proto__: Iterator.prototype,
                    get next() { throw new URIError('next getter'); },
                    get return() { throw new Error('should not close'); }
                };
                if (!throwsKind(URIError, () => badNextIter.join())) return false;

                var badStepIter = {
                    __proto__: Iterator.prototype,
                    next() { return 123; },
                    get return() { throw new Error('should not close'); }
                };
                return throwsKind(TypeError, () => badStepIter.join());
            });

            check('UTF-16 surrogate halves join cleanly across items and separator', () => {
                var a = ['\uD83D', '\uDE00'].values().join('');
                var c = ['x', 'y'].values().join('\uD83D\uDE00');
                var d = ['\uD83D', '\uDE00'].values().join('\uDE00');
                return a.length === 2 && a.codePointAt(0) === 0x1F600 &&
                    c.length === 4 && c.codePointAt(1) === 0x1F600 &&
                    d.length === 3 && d.codePointAt(0) === 0x1F600;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1008 join failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 4. GC cycle reclamation across includes() and join() error paths
    // ------------------------------------------------------------------
    auto alive_now = []() {
        return Heap::default_heap().collect_garbage({}).alive_cells;
    };
    alive_now();
    const size_t baseline = alive_now();
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            for (var i = 0; i < 1000; ++i) {
                var iter = {
                    __proto__: Iterator.prototype,
                    n: 0,
                    next() {
                        ++this.n;
                        return this.n <= 3 ? { done: false, value: this.n } : { done: true, value: undefined };
                    },
                    return() {
                        this.closed = iter;
                        return {};
                    }
                };
                iter.self = iter;
                iter.includes(2);
                try { iter.includes(1, -1); } catch (e) {}
                iter.join(':');
                try { iter.join({ toString() { throw new Error('x'); } }); } catch (e) {}
            }
        )JS");
    }
    const size_t after = alive_now();
    if (after != baseline) {
        std::cerr << "1008 GC delta: baseline=" << baseline << " after=" << after << "\n";
    }
    assert(after == baseline);
}
