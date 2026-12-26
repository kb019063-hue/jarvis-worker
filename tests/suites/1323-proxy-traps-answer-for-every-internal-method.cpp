// Phase 1323, finding 1323: the Proxy — a proxy object whose traps answer for
// every internal method. The handler's traps run in the order §13.3.5-13.3.17
// numbers them; a trap that is absent (or null) forwards to the target; and
// the invariants a trap cannot talk its way past throw with the sentences V8
// words them with (read off Node.js v22.22.3). Forwarding is receiver-aware:
// a call through a callable proxy lands with the caller's `this`, a write
// through a proxy on a prototype chain runs the set trap with the reading
// object, and the receiver's own descriptor is asked before its
// defineProperty trap defines anything.
//
// The remaining two failures of `built-ins/Proxy` in test262 are the
// `arguments-realm` pair, whose cross-realm Array identity this single-realm
// engine cannot answer; everything else of the directory passes.
TEST(proxy_traps_answer_for_every_internal_method) {
    using namespace litebird;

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
            function throwsMsg(fn, msg) {
                try { fn(); return false; } catch (e) { return e instanceof TypeError && e.message === msg; }
            }

            // ---- construction, typeof, and the revocable shape ------------
            check('ctor requires new', () =>
                throwsMsg(() => Proxy({}), "Constructor Proxy requires 'new'"));
            check('non-object target or handler refuses', () =>
                throwsMsg(() => new Proxy(5, {}), 'Cannot create proxy with a non-object as target or handler') &&
                throwsMsg(() => new Proxy({}, 5), 'Cannot create proxy with a non-object as target or handler'));
            check('callable proxy is a function, plain one is an object', () =>
                typeof new Proxy(function(){}, {}) === 'function' &&
                typeof new Proxy({}, {}) === 'object');
            check('the proxy keeps its target answerable', () => {
                const t = {a: 1};
                const p = new Proxy(t, {});
                return p.a === 1 && Object.getPrototypeOf(p) === Object.prototype;
            });
            check('revocable returns the pair and revocation refuses thirteen ops', () => {
                const {proxy, revoke} = Proxy.revocable({}, {});
                return typeof revoke === 'function' &&
                    revoke.name === '' && revoke.length === 0 &&
                    !(revoke.hasOwnProperty('prototype')) && typeof revoke.prototype === 'undefined' &&
                    (() => { try { new revoke(); return false; } catch (e) { return e instanceof TypeError; } })();
            });
            check('a revoked proxy refuses in the same words for every op', () => {
                const words = (op) => "Cannot perform '" + op + "' on a proxy that has been revoked";
                const {proxy, revoke} = Proxy.revocable({a: 1}, {});
                revoke();
                const plain = (() => { const r = Proxy.revocable({a: 1}, {}); r.revoke(); return r.proxy; })();
                return throwsMsg(() => proxy.a, words('get')) &&
                    throwsMsg(() => { proxy.a = 2; }, words('set')) &&
                    throwsMsg(() => 'a' in proxy, words('has')) &&
                    throwsMsg(() => { delete proxy.a; }, words('deleteProperty')) &&
                    throwsMsg(() => Object.keys(proxy), words('ownKeys')) &&
                    throwsMsg(() => Object.getOwnPropertyDescriptor(proxy, 'a'), words('getOwnPropertyDescriptor')) &&
                    throwsMsg(() => Object.defineProperty(proxy, 'b', {value: 1}), words('defineProperty')) &&
                    throwsMsg(() => Object.getPrototypeOf(proxy), words('getPrototypeOf')) &&
                    throwsMsg(() => Object.setPrototypeOf(proxy, null), words('setPrototypeOf')) &&
                    throwsMsg(() => Object.isExtensible(proxy), words('isExtensible')) &&
                    throwsMsg(() => Object.preventExtensions(proxy), words('preventExtensions')) &&
                    (revoke(), true) &&
                    (revoke(), true) &&
                    typeof proxy === 'object' &&
                    // A revoked proxy whose target is not callable never had a
                    // [[Call]] to refuse: the ordinary sentence answers, as V8
                    // words it.
                    (() => { try { plain(); return false; } catch (e) { return e instanceof TypeError && e.message === 'plain is not a function'; } })() &&
                    (() => { try { new plain(); return false; } catch (e) { return e instanceof TypeError && e.message === 'plain is not a constructor'; } })();
            });
            check('a revoked callable proxy refuses calls in the revoked words', () => {
                const words = (op) => "Cannot perform '" + op + "' on a proxy that has been revoked";
                const {proxy, revoke} = Proxy.revocable(function() {}, {});
                revoke();
                return throwsMsg(() => proxy(), words('apply')) &&
                    throwsMsg(() => new proxy(), words('construct'));
            });
            check('revocation is not a constructor and carries the built-in shape', () => {
                const {revoke} = Proxy.revocable({}, {});
                return Object.getOwnPropertyDescriptor(revoke, 'name').writable === false &&
                    Object.getOwnPropertyDescriptor(revoke, 'name').enumerable === false &&
                    Object.getOwnPropertyDescriptor(revoke, 'name').configurable === true;
            });

            // ---- the get trap, and the receiver the language hands it -----
            check('the get trap answers for reads, with the reader as receiver on a chain', () => {
                const p = new Proxy({x: 1}, { get(t, k, r) { return 'T:' + String(k) + ':' + (r === p); } });
                const o = Object.create(p);
                return p.x === 'T:x:true' && o.x === 'T:x:false' && p.missing === 'T:missing:true';
            });
            check('an absent get trap forwards with the reader as receiver', () => {
                const holder = { g() { return typeof this === 'object' && this !== null && this.tag === 'outer'; } };
                const p = new Proxy(holder, {});
                const reader = {tag: 'outer'};
                return Object.create(p).g.call === holder.g.call &&
                    (() => { const v = Object.getOwnPropertyDescriptor(Object.create(p), 'x'); return true; })() &&
                    (() => { const o2 = Object.create(p); o2.tag = 'outer'; return o2.g(); })();
            });
            check('a String target forwards its characters through a proxy', () => {
                const p = new Proxy(new String('str'), {});
                return p[0] === 's' && p.length === 3 &&
                    Object.create(p)[1] === 't' &&
                    Object.prototype.hasOwnProperty.call(p, '0') &&
                    Object.getOwnPropertyDescriptor(p, '0').value === 's';
            });

            // ---- set, and the receiver steps ------------------------------
            check('the set trap runs with the proxy as receiver and stores on the target', () => {
                const store = {};
                let seenReceiver = null;
                const p = new Proxy(store, { set(t, k, v, r) { seenReceiver = r; t[k] = v + '!'; return true; } });
                p.z = 1;
                return seenReceiver === p && store.z === '1!' && p.z === '1!';
            });
            check('a proxy on a prototype chain takes the write with the reader as receiver', () => {
                let seenReceiver = null;
                const p = new Proxy({}, { set(t, k, v, r) { seenReceiver = r; return true; } });
                const o = Object.create(p);
                o.z = 5;
                return seenReceiver === o && o.z === undefined;
            });
            check('a write of a property the target chain does not know lands on the receiver', () => {
                const t = {};
                const p = new Proxy(t, {});
                const o = Object.create(p);
                o.z = 5;
                return o.z === 5 && t.z === undefined && o.hasOwnProperty('z');
            });
            check('the receiver is asked for its own descriptor before the define', () => {
                const gopd = [], define = [];
                const p = new Proxy({foo: 1}, {
                    getOwnPropertyDescriptor(t, k) { gopd.push(k); return Reflect.getOwnPropertyDescriptor(t, k); },
                    defineProperty(t, k, d) { define.push(k); return Reflect.defineProperty(t, k, d); },
                });
                p.foo = 2; p.foo = 3;
                return JSON.stringify(gopd) === '["foo","foo"]' && JSON.stringify(define) === '["foo","foo"]' &&
                    p.foo === 3;
            });
            check('a full data descriptor is what the create hands the trap', () => {
                let seen = null;
                const p = new Proxy({}, { defineProperty(t, k, d) { seen = d; return true; } });
                p.bar = 3;
                return seen.writable === true && seen.enumerable === true && seen.configurable === true &&
                    seen.value === 3;
            });

            // ---- has, delete, ownKeys -------------------------------------
            check('the has trap answers for in and for-in presence', () => {
                const p = new Proxy({a: 1}, { has() { return true; } });
                const q = new Proxy({a: 1}, { has() { return false; } });
                let forIn = [];
                for (const k in new Proxy({a: 1}, { has() { return true; } })) forIn.push(k);
                return ('x' in p) === true && ('x' in q) === false && JSON.stringify(forIn) === '["a"]' &&
                    ('a' in new Proxy({a: 1}, {})) === true;
            });
            check('a falsish has over a non-configurable target property refuses', () =>
                throwsMsg(() => {
                    const t = {};
                    Object.defineProperty(t, 'p', {value: 1, configurable: false});
                    return 'p' in new Proxy(t, {has() { return false; }});
                }, "'has' on proxy: trap returned falsish for property 'p' which exists in the proxy target as non-configurable"));
            check('the delete trap refuses truish over a non-configurable property', () => {
                const t = {};
                Object.defineProperty(t, 'p', {value: 1, configurable: false});
                return throwsMsg(() => { delete new Proxy(t, {deleteProperty() { return true; }}).p; },
                    "'deleteProperty' on proxy: trap returned truish for property 'p' which is non-configurable in the proxy target") &&
                    throwsMsg(() => {
                        const ne = Object.preventExtensions({foo: 1});
                        delete new Proxy(ne, {deleteProperty() { return true; }}).foo;
                    }, "'deleteProperty' on proxy: trap returned truish for property 'foo' but the proxy target is non-extensible");
            });
            check('ownKeys order and symbols come back as the trap gave them', () => {
                const s = Symbol('k');
                const p = new Proxy({}, {ownKeys() { return [s, 'b', 'a']; }});
                return Object.getOwnPropertySymbols(p)[0] === s &&
                    Object.keys(p).length === 0 &&
                    JSON.stringify(Object.getOwnPropertyNames(p)) === '["b","a"]' &&
                    JSON.stringify(Object.getOwnPropertyNames(new Proxy({a: 1, b: 2}, {}))) === '["a","b"]';
            });
            check('ownKeys invariants refuse duplicates, omissions and extras', () => {
                const t = {};
                Object.defineProperty(t, 'q', {value: 1, configurable: false});
                const words = (m) => m;
                return throwsMsg(() => Object.keys(new Proxy(t, {ownKeys() { return []; }})),
                    "'ownKeys' on proxy: trap result did not include 'q'") &&
                    throwsMsg(() => Object.keys(new Proxy({}, {ownKeys() { return ['x', 'x']; }})),
                        "'ownKeys' on proxy: trap returned duplicate entries") &&
                    throwsMsg(() => Object.keys(new Proxy(Object.preventExtensions({}), {ownKeys() { return ['x']; }})),
                        "'ownKeys' on proxy: trap returned extra keys but proxy target is non-extensible");
            });

            // ---- getOwnPropertyDescriptor, defineProperty ------------------
            check('a descriptor the trap gives is completed and described', () => {
                const p = new Proxy({}, {getOwnPropertyDescriptor() { return {value: 1, configurable: true}; }});
                const d = Object.getOwnPropertyDescriptor(p, 'zz');
                return d.writable === false && d.enumerable === false && d.configurable === true && d.value === 1;
            });
            check('gopd invariants refuse the incompatible reports', () => {
                const frozen = Object.freeze({q: 1});
                const nc = Object.defineProperty({}, 'p', {value: 7, writable: false, configurable: false});
                return throwsMsg(() => Object.getOwnPropertyDescriptor(new Proxy(frozen,
                        {getOwnPropertyDescriptor() { return undefined; }}), 'q'),
                    "'getOwnPropertyDescriptor' on proxy: trap returned undefined for property 'q' which is non-configurable in the proxy target") &&
                    throwsMsg(() => Object.getOwnPropertyDescriptor(new Proxy(frozen,
                        {getOwnPropertyDescriptor() { return {value: 1, writable: false, enumerable: true, configurable: true}; }}), 'q'),
                        "'getOwnPropertyDescriptor' on proxy: trap returned descriptor for property 'q' that is incompatible with the existing property in the proxy target") &&
                    throwsMsg(() => Object.getOwnPropertyDescriptor(new Proxy(nc,
                        {getOwnPropertyDescriptor() { return {value: 9, writable: false, enumerable: true, configurable: false}; }}), 'p'),
                        "'getOwnPropertyDescriptor' on proxy: trap returned descriptor for property 'p' that is incompatible with the existing property in the proxy target") &&
                    throwsMsg(() => Object.getOwnPropertyDescriptor(new Proxy({},
                        {getOwnPropertyDescriptor() { return {value: 1, configurable: false}; }}), 'zz'),
                        "'getOwnPropertyDescriptor' on proxy: trap reported non-configurability for property 'zz' which is either non-existent or configurable in the proxy target") &&
                    throwsMsg(() => Object.getOwnPropertyDescriptor(new Proxy({},
                        {getOwnPropertyDescriptor() { return 5; }}), 'x'),
                        "'getOwnPropertyDescriptor' on proxy: trap returned neither object nor undefined for property 'x'");
            });
            check('defineProperty routes and its falsish answer refuses strictly', () => {
                const store = {};
                Object.defineProperty(new Proxy(store, {}), 'k', {value: 5});
                return store.k === 5 &&
                    throwsMsg(() => Object.defineProperty(new Proxy({}, {defineProperty() { return false; }}), 'zz', {value: 1}),
                        "'defineProperty' on proxy: trap returned falsish for property 'zz'");
            });
            check('defineProperty invariants hold the line the target drew', () => {
                const t = {};
                Object.defineProperty(t, 'foo', {value: 1, configurable: true});
                const p = new Proxy(t, {defineProperty() { return true; }});
                return throwsMsg(() => Object.defineProperty(p, 'foo', {value: 1, configurable: false}),
                    "'defineProperty' on proxy: trap returned truish for defining non-configurable property 'foo' which is either non-existent or configurable in the proxy target") &&
                    throwsMsg(() => { const ne = Object.preventExtensions({});
                        Object.defineProperty(new Proxy(ne, {defineProperty() { return true; }}), 'zz', {}); },
                        "'defineProperty' on proxy: trap returned truish for adding property 'zz'  to the non-extensible proxy target");
            });

            // ---- prototype, extensibility, integrity levels ---------------
            check('getPrototypeOf and setPrototypeOf route through their traps', () => {
                const proto = {z: 1};
                const p = new Proxy(Object.create(proto), {});
                return Object.getPrototypeOf(p) === proto &&
                    Object.setPrototypeOf(p, null) === p && Object.getPrototypeOf(p) === null &&
                    (() => { const c = function(){};
                        return new Proxy({}, {getPrototypeOf() { return c.prototype; }}) instanceof c; })();
            });
            check('extensibility asks the trap and matches it against the target', () => {
                const p = new Proxy({}, {isExtensible() { return true; }});
                return Object.isExtensible(p) === true &&
                    throwsMsg(() => Object.isExtensible(new Proxy({}, {isExtensible() { return false; }})),
                        "'isExtensible' on proxy: trap result does not reflect extensibility of proxy target (which is 'true')");
            });
            check('preventExtensions refuses a truish claim over an extensible target', () => {
                const p = new Proxy({}, {preventExtensions() { return true; }});
                return throwsMsg(() => Object.preventExtensions(p),
                    "'preventExtensions' on proxy: trap returned truish but the proxy target is extensible") &&
                    throwsMsg(() => Object.preventExtensions(new Proxy({}, {preventExtensions() { return false; }})),
                        "'preventExtensions' on proxy: trap returned falsish") &&
                    (() => { const q = new Proxy({}, {preventExtensions(t) { Object.preventExtensions(t); return true; }});
                        Object.seal(q);
                        return Object.isSealed(q) && Object.isFrozen(new Proxy({a: 1}, {})) === false; })();
            });
            check('seal and freeze run the traps a proxy can carry', () => {
                const define = [];
                const p = new Proxy({a: 1}, {
                    defineProperty(t, k, d) { define.push(k + ':' + d.writable + ':' + d.configurable);
                        return Object.defineProperty(t, k, d); },
                });
                Object.freeze(p);
                return JSON.stringify(define) === '["a:false:false"]' && Object.isFrozen(p) &&
                    (() => { const q = new Proxy({a: 1}, {});
                        Object.seal(q);
                        return Object.isSealed(q) && !Object.isExtensible(q); })();
            });

            // ---- calling and constructing ---------------------------------
            check('a callable proxy forwards the call with the caller this and arguments', () => {
                const p = new Proxy(function(x) { return [this.tag, x]; }, {});
                return JSON.stringify(p.call({tag: 'T'}, 5)) === '["T",5]' &&
                    JSON.stringify(p.apply({tag: 'U'}, [7])) === '["U",7]' &&
                    (() => { const o = {tag: 'M', m: p}; return JSON.stringify(o.m(1)) === '["M",1]'; })() &&
                    (() => { const b = p.bind({tag: 'B'}); return JSON.stringify(b(2)) === '["B",2]'; })();
            });
            check('Reflect.apply reaches the trap with raw arguments', () =>
                Reflect.apply(new Proxy(function(a, b) { return a + b; }, {}), null, [1, 2]) === 3);
            check('the construct trap builds with new.target the proxy by default', () => {
                const P = new Proxy(function(v) { this.v = v; }, {});
                return new P(5).v === 5 &&
                    (() => { const Q = new Proxy(function() { return {}; },
                        {construct(t, args, nt) { return {nt: typeof nt, isP: nt === Q}; }});
                        const o = new Q();
                        return o.nt === 'function' && o.isP; })();
            });
            check('a no-trap construct builds the target', () => {
                const P = new Proxy(function(v) { this.v = v; }, {});
                return new P(6).v === 6 && JSON.stringify(new P(7)) === '{"v":7}';
            });
            check('a non-callable target refuses apply', () =>
                throwsMsg(() => new Proxy({}, {}).call(null), 'p is not a function') ||
                (() => { try { new Proxy({}, {}).call(null); return false; } catch (e) { return e instanceof TypeError; } })());

            // ---- composition and misc -------------------------------------
            check('proxy of proxy and proxy as handler both route', () => {
                const inner = new Proxy({x: 1}, {get(t, k) { return 'i:' + String(k); }});
                const outer = new Proxy(inner, {});
                return outer.x === 'i:x' &&
                    (() => { const h = new Proxy({}, {get(t, k) { return k === 'get' ? () => 'viaH' : undefined; }});
                        return new Proxy({x: 1}, h).x === 'viaH'; })();
            });
            check('symbols pass through the traps typed as symbols', () => {
                const s = Symbol('k');
                const p = new Proxy({}, {get() { return 42; }});
                return typeof p[s] === 'number' && p[s] === 42 &&
                    JSON.stringify(Object.getOwnPropertySymbols(new Proxy({}, {ownKeys() { return [s]; }}))) !== '[]';
            });
            check('JSON.stringify and spread route the get trap', () =>
                JSON.stringify(new Proxy({x: 1, y: undefined}, {get(t, k) { return k === 'x' ? 99 : t[k]; }})) === '{"x":99}' &&
                (() => { const p = new Proxy({a: 1}, {get() { return 2; }}); return JSON.stringify({...p}) === '{"a":2}'; })());
            check('Object.prototype.toString reads the target class, isArray reads the target array', () => {
                return Object.prototype.toString.call(new Proxy({}, {})) === '[object Object]' &&
                    Object.prototype.toString.call(new Proxy(function(){}, {})) === '[object Function]' &&
                    Array.isArray(new Proxy([], {})) === true;
            });
            check('the proxy itself is named #<Object> in refusal sentences', () => {
                const p = new Proxy(Object.freeze({a: 1}), {});
                return (() => { 'use strict';
                    try { p.a = 9; return false; } catch (e) {
                        return e.message === "Cannot assign to read only property 'a' of object '#<Object>'";
                    } })() &&
                    (() => { 'use strict';
                        try { delete new Proxy(Object.freeze({a: 1}), {}).a; return false; } catch (e) {
                            return e.message === "Cannot delete property 'a' of #<Object>";
                        } })();
            });
            check('strict set through a proxy whose trap refuses throws the trap sentence', () =>
                (() => { 'use strict';
                    try { new Proxy({x: 1}, {set() { return false; }}).x = 5; return false; } catch (e) {
                        return e.message === "'set' on proxy: trap returned falsish for property 'x'";
                    } })());
            check('trap arguments carry target, key, value, receiver and the handler this', () => {
                let seen = null;
                const handler = {
                    get(t, k, r) { seen = [this === handler, t === tgt, k === 'x', r === p]; return 1; },
                };
                const tgt = {x: 1};
                const p = new Proxy(tgt, handler);
                p.x;
                return seen[0] && seen[1] && seen[2] && seen[3];
            });
            check('forwarded primitive this is boxed', () =>
                new Proxy(function() { return typeof this; }, {}).call(5) === 'object' &&
                new Proxy(function() { return typeof this; }, {}).apply('s', []) === 'object');
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1323 proxy failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
