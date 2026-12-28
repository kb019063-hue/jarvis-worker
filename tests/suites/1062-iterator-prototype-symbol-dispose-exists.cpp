// Phase 1062, finding 1062: Iterator.prototype[Symbol.dispose] exists —
// explicit resource management's iterator hook, calling `return` with no
// arguments, answering undefined, and (unlike IteratorClose) not checking
// the result for objectness.
TEST(iterator_prototype_symbol_dispose_exists) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. Shape: typeof, name, length, descriptor, inheritance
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
            var D = Iterator.prototype[Symbol.dispose];

            check('typeof is function', () => typeof D === 'function');
            check('name', () => D.name === '[Symbol.dispose]');
            check('length', () => D.length === 0);
            check('proto is Function.prototype', () =>
                Object.getPrototypeOf(D) === Function.prototype);
            check('prop-desc', () => {
                var d = Object.getOwnPropertyDescriptor(Iterator.prototype, Symbol.dispose);
                return d.writable && !d.enumerable && d.configurable && d.value === D;
            });
            check('helpers inherit it', () => {
                var h = [].values().map(v => v);
                return h[Symbol.dispose] === D && typeof h[Symbol.dispose] === 'function';
            });
            check('generators inherit it', () => {
                var g = (function* () { yield 1; })();
                return g[Symbol.dispose] === D;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1062 shape failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 2. Call semantics: forwarding, coercion, unchecked result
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
            var D = Iterator.prototype[Symbol.dispose];

            check('calls return with no arguments, answers undefined', () => {
                var log = [];
                var r = D.call({
                    return: function () { log.push(arguments.length); return { done: true }; }
                });
                return r === undefined && log.length === 1 && log[0] === 0;
            });
            check('extra arguments are not forwarded', () => {
                var log = [];
                D.call({ return: function () { log.push(arguments.length); } }, 1, 2);
                return log.length === 1 && log[0] === 0;
            });
            check('missing or nullish return answers undefined', () =>
                D.call({}) === undefined &&
                D.call({ return: undefined }) === undefined &&
                D.call({ return: null }) === undefined);
            check('non-callable return is TypeError', () =>
                throwsKind(TypeError, () => D.call({ return: 42 })) &&
                throwsKind(TypeError, () => D.call({ return: 'x' })));
            check('primitive result is accepted', () =>
                D.call({ return: () => 42 }) === undefined &&
                D.call({ return: () => 'x' }) === undefined);
            check('nullish this is TypeError', () =>
                throwsKind(TypeError, () => D.call(null)) &&
                throwsKind(TypeError, () => D.call(undefined)));
            check('other primitives pass through', () =>
                D.call(42) === undefined && D.call('s') === undefined && D.call(true) === undefined);
            check('abrupts propagate', () =>
                throwsKind(RangeError, () => D.call({ return: () => { throw new RangeError('x'); } })));
            check('throwing return getter propagates', () => {
                var o = {};
                Object.defineProperty(o, 'return', { get: () => { throw new RangeError('g'); } });
                return throwsKind(RangeError, () => D.call(o));
            });
            check('disposes a live generator', () => {
                var g = (function* () { yield 1; yield 2; })();
                g.next();
                var r = D.call(g);
                var after = g.next();
                return r === undefined && after.done === true;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1062 semantics failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
