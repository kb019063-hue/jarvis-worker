// Phase 586, finding 586: assignment reference resolution, ToPropertyKey deferral,
// super PutValue/GetValue base ordering, logical NamedEvaluation, and strict global writes.
TEST(assignment_and_super_reference_semantics) {
    auto verify_script = [](JsInterpreter& js) {
        js.eval(R"JS(
            var failures = [];
            function same(label, got, want) {
                if (got !== want) failures.push(label + ': got ' + String(got) + ', wanted ' + String(want));
            }
            function throwsKind(label, ctor, fn) {
                try {
                    fn();
                    failures.push(label + ': expected ' + ctor.name + ', no throw');
                } catch (e) {
                    if (!e || e.constructor !== ctor) {
                        failures.push(label + ': expected ' + ctor.name + ', got ' + String(e));
                    }
                }
            }

            // 1. Computed property key ToPropertyKey is deferred until PutValue (after RHS),
            //    while nullish base refusal also happens after RHS without running ToPropertyKey.
            (function () {
                function Sentinel() {}
                var obj = {};
                var prop = { toString: function () { failures.push('prop.toString ran early'); return 'x'; } };
                var rhs = function () { throw new Sentinel(); };
                throwsKind('computed key deferred after throwing RHS', Sentinel, function () {
                    obj[prop] = rhs();
                });

                var log = [];
                var key = { toString: function () { log.push('toString'); return 'k'; } };
                obj[key] = (log.push('rhs'), 42);
                same('RHS runs before ToPropertyKey', log.join(','), 'rhs,toString');
                same('computed write lands on key', obj.k, 42);

                var nullishCount = 0;
                var poisonKey = { toString: function () { failures.push('nullish base ran ToPropertyKey'); return 'x'; } };
                throwsKind('nullish computed assignment throws TypeError', TypeError, function () {
                    null[poisonKey] = (nullishCount += 1);
                });
                same('nullish computed assignment evaluates RHS first', nullishCount, 1);

                // Compound and update evaluate ToPropertyKey exactly once (in GetValue).
                var once = 0;
                var onceKey = { toString: function () { once += 1; return 'c'; } };
                obj.c = 10;
                obj[onceKey] += 5;
                same('compound ToPropertyKey runs once', once, 1);
                same('compound result', obj.c, 15);
                ++obj[onceKey];
                same('update ToPropertyKey runs once', once, 2);
                same('update result', obj.c, 16);
            })();

            // 2. Identifier reference is resolved before RHS eval("var ...") runs.
            (function () {
                var x = 0;
                var inner = ({
                    m() {
                        x = (eval('var x = 2;'), 1);
                        return x;
                    }
                }).m();
                same('plain assign inner eval var stays 2', inner, 2);
                same('plain assign outer x becomes 1', x, 1);

                var y = 3;
                var innerY = ({
                    m() {
                        y *= (eval('var y = 2;'), 4);
                        return y;
                    }
                }).m();
                same('compound assign inner eval var stays 2', innerY, 2);
                same('compound assign outer y becomes 12', y, 12);

                // Unresolvable strict identifier does not bind to inner eval("var ...").
                var uErr = null;
                (function () {
                    'use strict';
                    try {
                        missingInOuter = (eval('var missingInOuter = 7;'), 9);
                    } catch (e) {
                        uErr = e;
                    }
                })();
                same('strict unresolvable after eval throws ReferenceError', uErr && uErr.constructor === ReferenceError, true);
            })();

            // 3. Keyed and iterator destructuring resolve property reference targets before GetV / IteratorStep
            //    and defer ToPropertyKey until PutValue.
            (function () {
                var kLog = [];
                var src = {
                    get p() { kLog.push('get'); return 99; }
                };
                var srcKey = { toString: function () { kLog.push('src-key-str'); return 'p'; } };
                var dst = {};
                var dstKey = { toString: function () { kLog.push('dst-key-str'); return 'q'; } };
                ({ [(kLog.push('src-key'), srcKey)]: (kLog.push('dst'), dst)[(kLog.push('dst-key'), dstKey)] } = (kLog.push('src'), src));
                same('keyed destructuring evaluation order',
                     kLog.join(','),
                     'src,src-key,src-key-str,dst,dst-key,get,dst-key-str');
                same('keyed destructuring target received value', dst.q, 99);

                var iLog = [];
                var iterTarget = {};
                var iterKey = { toString: function () { iLog.push('target-key-str'); return 'r'; } };
                var iterable = {};
                iterable[Symbol.iterator] = function () {
                    iLog.push('iterator');
                    return {
                        next: function () { iLog.push('step'); return { done: false, value: 7 }; },
                        return: function () { iLog.push('return'); return {}; }
                    };
                };
                [(iLog.push('target'), iterTarget)[(iLog.push('target-key'), iterKey)]] = (iLog.push('source'), iterable);
                same('iterator destructuring evaluation order',
                     iLog.join(','),
                     'source,iterator,target,target-key,step,target-key-str,return');
                same('iterator destructuring target received value', iterTarget.r, 7);

                // Object destructuring resolves identifier before default eval("var ...").
                var ox = 0;
                var oInner = ({
                    m() {
                        ({ p: ox = (eval('var ox = 5;'), 11) } = {});
                        return ox;
                    }
                }).m();
                same('object destructuring identifier inner eval var', oInner, 5);
                same('object destructuring identifier outer var', ox, 11);

                // Resolved with-binding survives property deletion during RHS.
                var wx = 0;
                var wScope = { wx: 1 };
                with (wScope) {
                    wx = (delete wScope.wx, 2);
                }
                same('with-binding restored deleted property on wScope', wScope.wx, 2);
                same('with-binding did not overwrite outer wx', wx, 0);
            })();

            // 4. super property reference order, null-prototype TypeError, and receiver PutValue.
            (function () {
                class NullProto extends null {
                    m() { return super.x; }
                    mc() { return super['x']; }
                    static setDot(counter) { super.x = counter(); }
                    static setIdx(counter) { super[0] = counter(); }
                }
                Object.setPrototypeOf(NullProto, null);
                throwsKind('super.x on null proto class throws TypeError', TypeError, function () {
                    NullProto.prototype.m();
                });
                throwsKind('super[x] on null proto class throws TypeError', TypeError, function () {
                    NullProto.prototype.mc();
                });
                var c1 = 0;
                throwsKind('super.x = rhs on null proto throws TypeError', TypeError, function () {
                    NullProto.setDot(function () { c1 += 1; return 1; });
                });
                same('super.x = rhs on null proto evaluates RHS first', c1, 1);
                var c2 = 0;
                throwsKind('super[0] = rhs on null proto throws TypeError', TypeError, function () {
                    NullProto.setIdx(function () { c2 += 1; return 1; });
                });
                same('super[0] = rhs on null proto evaluates RHS first', c2, 1);

                var setLog = [];
                var proto1 = {
                    p: 1,
                    set q(v) { setLog.push('proto1:' + v + ':' + (this === holder)); },
                    m() { return 'from-proto1'; }
                };
                var proto2 = {
                    p: -10,
                    set q(v) { setLog.push('proto2:' + v); },
                    m() { return 'from-proto2'; }
                };
                var holder = {
                    __proto__: proto1,
                    getProp(k) { return super[k]; },
                    callProp(k) { return super[k](); },
                    setProp(k, v) { super[k] = v; },
                    addProp(k) { return super[k] += 1; },
                    incProp(k) { return ++super[k]; }
                };
                var kGet = { toString() { Object.setPrototypeOf(holder, proto2); return 'p'; } };
                same('super[k] captures GetSuperBase before ToPropertyKey', holder.getProp(kGet), 1);
                Object.setPrototypeOf(holder, proto1);
                var kCall = { toString() { Object.setPrototypeOf(holder, proto2); return 'm'; } };
                same('super[k]() captures GetSuperBase before ToPropertyKey', holder.callProp(kCall), 'from-proto1');
                Object.setPrototypeOf(holder, proto1);
                var kSet = { toString() { Object.setPrototypeOf(holder, proto2); return 'q'; } };
                holder.setProp(kSet, 88);
                same('super[k] = v dispatches to captured proto setter with receiver this',
                     setLog.join(','), 'proto1:88:true');
                Object.setPrototypeOf(holder, proto1);
                var kAdd = { toString() { Object.setPrototypeOf(holder, proto2); return 'p'; } };
                same('super[k] += 1 uses captured super base', holder.addProp(kAdd), 2);
                same('super[k] += 1 creates own property on receiver', holder.p, 2);
                delete holder.p;
                Object.setPrototypeOf(holder, proto1);
                var kInc = { toString() { Object.setPrototypeOf(holder, proto2); return 'p'; } };
                same('++super[k] uses captured super base', holder.incProp(kInc), 2);

                // super[prop] = rhs() defers ToPropertyKey until after rhs().
                function RhsErr() {}
                var poisonSuperKey = { toString() { failures.push('super key coerced before rhs'); return 'x'; } };
                class Base {}
                class Sub extends Base {
                    f() {
                        super[poisonSuperKey] = (function () { throw new RhsErr(); })();
                    }
                }
                throwsKind('super[key] = rhs() defers ToPropertyKey', RhsErr, function () {
                    (new Sub()).f();
                });

                // Strict super write to read-only proto property or getter-only accessor throws TypeError.
                var roProto = {};
                Object.defineProperty(roProto, 'ro', { value: 1, writable: false });
                Object.defineProperty(roProto, 'roAcc', { get: function () { return 2; } });
                class SubRo extends Base {
                    wRo() { 'use strict'; super.ro = 9; }
                    wAcc() { 'use strict'; super.roAcc = 9; }
                }
                Object.setPrototypeOf(SubRo.prototype, roProto);
                throwsKind('strict super write to non-writable proto throws TypeError', TypeError, function () {
                    (new SubRo()).wRo();
                });
                throwsKind('strict super write to getter-only proto throws TypeError', TypeError, function () {
                    (new SubRo()).wAcc();
                });
            })();

            // 5. Logical assignment NamedEvaluation (&&=, ||=, ??=) for unparenthesised IdentifierReference.
            (function () {
                var a = 1;
                a &&= () => {};
                same('&&= arrow name', a.name, 'a');

                var b = 0;
                b ||= function () {};
                same('||= function name', b.name, 'b');

                var c = null;
                c ??= class {};
                same('??= class name', c.name, 'c');

                var d = 1;
                (d) &&= () => {};
                same('parenthesised (d) &&= stays anonymous', d.name, '');
            })();

            // 6. Strict writes to read-only globals (undefined, Infinity, NaN) throw TypeError.
            (function () {
                'use strict';
                var g = globalThis;
                throwsKind('globalThis.undefined = 42 throws TypeError', TypeError, function () {
                    g.undefined = 42;
                });
                throwsKind('globalThis.Infinity = 42 throws TypeError', TypeError, function () {
                    g.Infinity = 42;
                });
                throwsKind('globalThis.NaN = 42 throws TypeError', TypeError, function () {
                    g.NaN = 42;
                });
                same('Reflect.set(globalThis, undefined, 42) returns false',
                     Reflect.set(g, 'undefined', 42), false);
                same('globalThis.undefined remains undefined', g.undefined, undefined);
            })();

            // 7. GC survival across RHS / ToPropertyKey while Reference holds base, this_value, pending_key.
            (function () {
                var churn = function () {
                    for (var i = 0; i < 5000; i++) ({ n: i, s: 'x' + i });
                    if (typeof gc === 'function') gc();
                };
                var target = { keep: 1 };
                var keyObj = {
                    tag: 'gc-prop',
                    toString: function () {
                        churn();
                        return this.tag;
                    }
                };
                target[keyObj] = (function () {
                    churn();
                    return 321;
                })();
                same('GC during RHS and ToPropertyKey preserves Reference', target['gc-prop'], 321);

                var sProto = {
                    set slot(v) { this.written = v; }
                };
                var sObj = {
                    __proto__: sProto,
                    run() {
                        var k = { toString() { churn(); return 'slot'; } };
                        super[k] = (churn(), 654);
                    }
                };
                sObj.run();
                same('GC during super[k] = rhs preserves super receiver and key', sObj.written, 654);
            })();
        )JS");
        const std::string msg = js.eval("failures.join('; ')").to_string();
        if (!msg.empty()) std::fprintf(stderr, "586 failures: %s\n", msg.c_str());
        assert(msg.empty());
    };

    // Exercise both DOM Window mode (WindowExotic) and headless mode (assign_hook + property table).
    {
        TestPage page;
        verify_script(page.js);
    }
    {
        JsInterpreter headless(nullptr);
        verify_script(headless);
    }
}
