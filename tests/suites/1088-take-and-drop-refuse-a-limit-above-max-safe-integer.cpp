// Phase 1088, finding 1088: take and drop refuse a finite limit above
// MAX_SAFE_INTEGER with a RangeError, read off the untruncated number —
// 2^53 - 0.5 is refused though it truncates to MAX_SAFE_INTEGER — while
// Infinity stays unbounded.
TEST(take_and_drop_refuse_a_limit_above_max_safe_integer) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. The cap: boundary values, both methods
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
            function* g() { yield 1; yield 2; }
            var MAX = Number.MAX_SAFE_INTEGER;

            check('MAX_SAFE_INTEGER is valid', () => {
                g().take(MAX);
                g().drop(MAX);
                return true;
            });
            check('above MAX_SAFE_INTEGER is RangeError', () => {
                var bad = [MAX + 1, Math.pow(2, 53), 1e30];
                return bad.every(v =>
                    throwsKind(RangeError, () => g().take(v)) &&
                    throwsKind(RangeError, () => g().drop(v)));
            });
            check('cap reads the untruncated number', () =>
                throwsKind(RangeError, () => g().take(Math.pow(2, 53) - 0.5)) &&
                throwsKind(RangeError, () => g().drop(Math.pow(2, 53) - 0.5)));
            check('Infinity stays unbounded', () => {
                var t = Array.from(g().take(Infinity));
                var d = Array.from(g().drop(Infinity));
                return t.length === 2 && t[0] === 1 && t[1] === 2 && d.length === 0;
            });
            check('MAX_SAFE_INTEGER behaves as a huge limit', () => {
                var t = Array.from(g().take(MAX));
                var d = Array.from(g().drop(MAX));
                return t.length === 2 && d.length === 0;
            });
            check('older refusals unchanged', () => {
                var bad = [NaN, undefined, -1, -1.5, -Infinity, 0 - 1];
                return bad.every(v =>
                    throwsKind(RangeError, () => g().take(v)) &&
                    throwsKind(RangeError, () => g().drop(v)));
            });
            check('older acceptances unchanged', () => {
                g().take(0); g().take(-0); g().take(-0.5); g().take(null);
                g().take('5'); g().take(1.5); g().take(true);
                g().drop(0); g().drop(-0); g().drop(-0.5); g().drop(null);
                g().drop('5'); g().drop(1.5); g().drop(true);
                return Array.from(g().take(1.5)).length === 1;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1088 cap failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 2. Effect order and close-on-failure at the cap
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
            var MAX = Number.MAX_SAFE_INTEGER;

            check('ToNumber runs before next is read', () => {
                var effects = [];
                try {
                    Iterator.prototype.take.call(
                        {
                            get next() {
                                effects.push('get next');
                                return () => ({ done: true, value: undefined });
                            }
                        },
                        { valueOf: () => { effects.push('ToNumber'); return MAX + 1; } }
                    );
                } catch (e) {
                    if (!(e instanceof RangeError)) return false;
                }
                return effects.length === 1 && effects[0] === 'ToNumber';
            });
            check('cap failure closes the underlying', () => {
                for (var m of ['take', 'drop']) {
                    var closed = false;
                    var closable = {
                        __proto__: Iterator.prototype,
                        get next() { throw new Error('next should not be read'); },
                        return: () => { closed = true; return {}; }
                    };
                    if (!throwsKind(RangeError, () => closable[m](MAX + 1))) return false;
                    if (!closed) return false;
                }
                return true;
            });
            check('close error is masked by the RangeError', () => {
                var c = {
                    __proto__: Iterator.prototype,
                    get next() { throw new Error('next should not be read'); },
                    get return() { throw new Error('masked'); }
                };
                return throwsKind(RangeError, () => c.take(MAX + 1)) &&
                    throwsKind(RangeError, () => c.drop(MAX + 1));
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1088 order failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
