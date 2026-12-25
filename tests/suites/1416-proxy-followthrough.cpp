// Phase 1416, finding 1416: the Proxy follow-through — the built-ins outside
// built-ins/Proxy that still bypassed the traps route through the internal
// methods the standard hands them. IsArray (§7.2.2) unwraps a proxy to its
// target and refuses a revoked one; JSON.stringify's replacer walk, array
// serializer and enumerable-key walk ask Get, LengthOfArrayLike and
// GetOwnProperty through the traps; JSON.parse's reviver walk does the same;
// ArraySpeciesCreate asks IsArray before the species read; flat/flatMap walk
// HasProperty then Get per index with the species made first; concat's
// @@isConcatSpreadable default asks IsArray; OrdinaryHasInstance steps
// [[GetPrototypeOf]] and lets a trap's error out; GetFunctionRealm refuses a
// revoked proxy before the target is asked; and reverse exchanges only the
// pairs that have a place, which a trap log can see.
//
// Wording read off Node.js v22.22.3.
TEST(proxy_followthrough_builtins_route_through_traps) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    // ---- proxy_followthrough_isarray_through_traps ----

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

        // The plain answers are unchanged.
        check('isArray plain', () =>
            Array.isArray([]) === true && Array.isArray({}) === false &&
            Array.isArray((function(){ return arguments; })()) === false);
        check('isArray through proxies of arrays, any depth', () => {
            const deep = new Proxy(new Proxy([1], {}), {});
            return Array.isArray(deep) === true && Array.isArray(new Proxy({}, {})) === false;
        });
        // §7.2.2 step 3.a: the revoked handler is the null the standard reads.
        check('isArray of a revoked proxy throws the IsArray sentence', () => {
            const {proxy, revoke} = Proxy.revocable([], {});
            revoke();
            return throwsMsg(() => Array.isArray(proxy),
                "Cannot perform 'IsArray' on a proxy that has been revoked");
        });
        check('isArray of a proxy revoked two levels down throws too', () => {
            const {proxy, revoke} = Proxy.revocable([], {});
            const outer = new Proxy(proxy, {});
            revoke();
            return throwsMsg(() => Array.isArray(outer),
                "Cannot perform 'IsArray' on a proxy that has been revoked");
        });
        // JSON.parse's reviver asks IsArray of every value it walks: one
        // injected into the holder and revoked before the walk reaches it
        // throws from the walk itself.
        check('the reviver walk refuses a value revoked under it', () => {
            const {proxy, revoke} = Proxy.revocable([1, 2], {});
            let threw = null;
            try {
                JSON.parse('[0,1]', function (k, v) {
                    if (k === '0') { this[1] = proxy; revoke(); }
                    return v;
                });
            } catch (e) { threw = e.message; }
            return threw === "Cannot perform 'IsArray' on a proxy that has been revoked";
        });
    )JS");
    const std::string failed_1 = js.eval("failures.join('\\n')").to_string();
    if (!failed_1.empty()) std::cerr << "1416 isarray failures:\n" << failed_1 << "\n";
    assert(failed_1.empty());
    // ---- proxy_followthrough_json_stringify_through_traps ----

    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }

        // The PropertyList is LengthOfArrayLike + Get: the proxy's traps name
        // the properties, and `length` is asked of the trap, not the storage.
        check('the replacer allow-list is walked through the traps', () => {
            const p = new Proxy(['a', 'b'], {
                get(t, k) { return k === 'length' ? 2 : t[k]; },
            });
            return JSON.stringify({a: 1, b: 2, c: 3}, p) === '{"a":1,"b":2}';
        });
        check('the replacer list follows a trap-provided length', () => {
            const p = new Proxy(['a', 'b', 'c'], { get(t, k) { return k === 'length' ? 2 : t[k]; } });
            return JSON.stringify({a: 1, b: 2, c: 3}, p) === '{"a":1,"b":2}';
        });
        check('a revoked replacer throws from the IsArray', () => {
            const {proxy, revoke} = Proxy.revocable(['a'], {});
            revoke();
            try { JSON.stringify({a: 1}, proxy); return false; }
            catch (e) {
                return e instanceof TypeError &&
                    e.message === "Cannot perform 'IsArray' on a proxy that has been revoked";
            }
        });
        // SerializeJSONArray asks IsArray, then LengthOfArrayLike, then Get
        // per place — a proxy of an array serializes as one.
        check('a proxy of an array serializes as an array', () => {
            const p = new Proxy([], { get(t, k) { return k === 'length' ? 2 : Number(k); } });
            return JSON.stringify(p) === '[0,1]';
        });
        check('the array places are asked in index order', () => {
            const gets = [];
            const p = new Proxy([], { get(t, k) { gets.push(String(k)); return k === 'length' ? 3 : Number(k) + 1; } });
            const out = JSON.stringify(p);
            return out === '[1,2,3]' &&
                gets.join(',') === 'toJSON,length,0,1,2';
        });
        // SerializeJSONObject's K is the enumerable own keys: a proxy answers
        // the descriptor ask per key, and one that is there but not
        // enumerable writes nothing.
        check('a proxy key whose descriptor is not enumerable writes nothing', () => {
            const p = new Proxy({a: 1, b: 2}, {
                ownKeys() { return ['a', 'b']; },
                getOwnPropertyDescriptor(t, k) {
                    return {value: 1, enumerable: k === 'a', configurable: true, writable: true};
                },
            });
            return JSON.stringify(p) === '{"a":1}';
        });
        check('a plain object keeps hiding a non-enumerable key', () =>
            JSON.stringify(Object.defineProperty({}, 'a', {value: 1, enumerable: false})) === '{}');
        check('a proxy of an array of objects serializes the objects too', () => {
            const p = new Proxy([{x: 1}], { get(t, k) { return k === 'length' ? 1 : t[k]; } });
            return JSON.stringify(p) === '[{"x":1}]';
        });
    )JS");
    const std::string failed_2 = js.eval("failures.join('\\n')").to_string();
    if (!failed_2.empty()) std::cerr << "1416 stringify failures:\n" << failed_2 << "\n";
    assert(failed_2.empty());
    // ---- proxy_followthrough_json_parse_through_traps ----

    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }

        // InternalizeJSONProperty asks IsArray, then LengthOfArrayLike, then
        // Get per index — of the value it reads back from the holder, so the
        // checks here inject the proxy into the holder the way test262's
        // revived-proxy does, and the walk answers through the traps,
        // including places the storage does not have.
        check('the reviver walks a proxy of an array by its trap length', () => {
            const gets = [];
            const p = new Proxy([], {
                get(t, k) { gets.push(String(k)); return k === 'length' ? 2 : 9; },
            });
            JSON.parse('[1,2]', function (k, v) {
                if (k === '0') this[1] = p;
                return v;
            });
            return gets.join(',') === 'length,0,1';
        });
        check('the reviver walk deletes and redefines through the traps', () => {
            const log = [];
            const p = new Proxy([0, 0], {
                get(t, k, r) { log.push('get:' + String(k)); return Reflect.get(t, k, r); },
                deleteProperty(t, k) { log.push('del:' + String(k)); return true; },
                defineProperty(t, k, d) { log.push('def:' + String(k)); return Reflect.defineProperty(t, k, d); },
            });
            JSON.parse('[1,2]', function (k, v) {
                if (k === '0' && this !== p) this[1] = p;
                if (k === '0' && this === p) return undefined;
                if (k === '1' && this === p) return 'nine';
                return v;
            });
            // Place 0 of the proxy is dropped (Delete through the trap); its
            // place 1 is written back (CreateDataProperty through the trap).
            return log.includes('del:0') && log.includes('def:1');
        });
        check('the reviver walk of a proxy object asks own keys', () => {
            const keys = [];
            const p = new Proxy({x: 1, y: 2}, {
                ownKeys() { keys.push('asked'); return ['x', 'y']; },
                getOwnPropertyDescriptor() { return {value: 1, enumerable: true, configurable: true}; },
            });
            const seen = [];
            JSON.parse('[0,0]', function (k, v) {
                if (k === '0') this[1] = p;
                if (this === p) seen.push(k);
                return v;
            });
            return keys.length === 1 && seen.join(',') === 'x,y';
        });
        check('a proxy revoked mid-walk throws the revoked sentence', () => {
            const handle = Proxy.revocable([], {
                get(t, k) {
                    const v = Reflect.get(t, k);
                    if (String(k) === 'length') { handle.revoke(); return 1; }
                    return v;
                },
            });
            let threw = null;
            try {
                JSON.parse('[0,0]', function (k, v) {
                    if (k === '0') this[1] = handle.proxy;
                    return v;
                });
            } catch (e) { threw = e.message; }
            return threw === "Cannot perform 'get' on a proxy that has been revoked";
        });
    )JS");
    const std::string failed_3 = js.eval("failures.join('\\n')").to_string();
    if (!failed_3.empty()) std::cerr << "1416 parse failures:\n" << failed_3 << "\n";
    assert(failed_3.empty());
    // ---- proxy_followthrough_species_and_spreadable_through_traps ----

    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }

        // ArraySpeciesCreate asks IsArray(originalArray) first: a proxy of an
        // array consults the species through its traps, two levels deep.
        check('the species is honoured through two proxies', () => {
            function Ctor() {}
            const arr = [];
            arr.constructor = function () {};
            arr.constructor[Symbol.species] = Ctor;
            const px = new Proxy(new Proxy(arr, {}), {});
            const joined = Array.prototype.concat.call(px);
            return joined instanceof Ctor;
        });
        check('the species is honoured through a proxy by flat', () => {
            function Ctor() { this.tag = 'made'; }
            Ctor.prototype.tag = 'made';
            const arr = [1];
            arr.constructor = function () {};
            arr.constructor[Symbol.species] = Ctor;
            const px = new Proxy(arr, {});
            return Array.prototype.flat.call(px)[0] === 1;
        });
        check('a revoked proxy throws from the species ask', () => {
            const {proxy, revoke} = Proxy.revocable([1], {});
            revoke();
            try { proxy.concat(); return false; }
            catch (e) {
                return e instanceof TypeError &&
                    e.message === "Cannot perform 'get' on a proxy that has been revoked";
            }
        });
        // concat's spreadable default: @@isConcatSpreadable undefined asks
        // IsArray — a proxy of an array spreads, a plain object does not.
        check('a proxy of an array spreads by the IsArray default', () => {
            const p = new Proxy([9, 8], {
                get(t, k) { return k === 'length' ? 2 : (typeof k === 'symbol' ? undefined : Number(k)); },
            });
            const out = [].concat(p);
            return out.length === 2 && out[0] === 0 && out[1] === 1;
        });
        check('an explicit @@isConcatSpreadable still wins', () => {
            const p = new Proxy([9, 8], { get(t, k) { return k === Symbol.isConcatSpreadable ? false : undefined; } });
            return [].concat(p)[0] === p;
        });
        check('a revoked proxy throws from the spreadable read', () => {
            const {proxy, revoke} = Proxy.revocable([1], {});
            revoke();
            try { [1].concat(proxy); return false; }
            catch (e) { return e instanceof TypeError; }
        });
        // map/filter/slice/splice make their answers through the species of a
        // proxy receiver: the species read goes through the get trap.
        check('map makes its answer through a proxy receiver', () => {
            function Ctor() {}
            const arr = [1];
            arr.constructor = function () {};
            arr.constructor[Symbol.species] = Ctor;
            const px = new Proxy(arr, { get(t, k, r) { return Reflect.get(t, k, r); } });
            return Array.prototype.map.call(px, (x) => x + 1) instanceof Ctor;
        });
    )JS");
    const std::string failed_4 = js.eval("failures.join('\\n')").to_string();
    if (!failed_4.empty()) std::cerr << "1416 species failures:\n" << failed_4 << "\n";
    assert(failed_4.empty());
    // ---- proxy_followthrough_flat_flatmap_trap_order ----

    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }

        // flat: LengthOfArrayLike, ArraySpeciesCreate, then FlattenIntoArray's
        // HasProperty-then-Get per index, the innermost array last read — the
        // sequence test262's proxy-access-count pins.
        check('flat asks length, then the species, then Has/Get per place', () => {
            const gets = [], has = [];
            const h = {
                get(t, p, r) { gets.push(String(p)); return Reflect.get(t, p, r); },
                has(t, p) { has.push(String(p)); return Reflect.has(t, p); },
            };
            const inner = new Proxy([4, 3], h);
            const outer = new Proxy([2, [3, [4, 2], 2], 5, inner, 6], h);
            const out = Array.prototype.flat.call(outer, 3);
            return out.join(',') === '2,3,4,2,2,5,4,3,6' &&
                gets.join(',') === 'length,constructor,0,1,2,3,length,0,1,4' &&
                has.join(',') === '0,1,2,3,0,1,4';
        });
        // flatMap: the species exists before the first element is read, then
        // Has/Get per place of the receiver, and a mapped proxy of an array
        // flattens one level through its own traps.
        check('flatMap makes the species before the first read', () => {
            const gets = [], has = [];
            const p = new Proxy([2, [3], 5], {
                get(t, p, r) { gets.push(String(p)); return Reflect.get(t, p, r); },
                has(t, p) { has.push(String(p)); return Reflect.has(t, p); },
            });
            const out = p.flatMap((x) => x);
            return out.join(',') === '2,3,5' &&
                gets.join(',') === 'flatMap,length,constructor,0,1,2' &&
                has.join(',') === '0,1,2';
        });
        check('flatMap flattens a mapped proxy of an array', () => {
            const inner = new Proxy([1, 2], {});
            const out = [[3]].flatMap(() => inner);
            return out.length === 2 && out[0] === 1 && out[1] === 2;
        });
        check('flatMap keeps a mapped proxy inner by its own length', () => {
            const inner = new Proxy([1, 2], { get(t, k) { return k === 'length' ? 2 : t[k] + 10; } });
            const out = [0].flatMap(() => inner);
            return out.join(',') === '11,12';
        });
        check('flat refuses a value revoked under the walk', () => {
            const {proxy, revoke} = Proxy.revocable([1], {});
            const outer = new Proxy([proxy], {});
            revoke();
            try { outer.flat(2); return false; }
            catch (e) {
                return e instanceof TypeError &&
                    e.message === "Cannot perform 'IsArray' on a proxy that has been revoked";
            }
        });
        // HasProperty is asked per index, before Get: a receiver whose own
        // keys list no integer can still have places the has trap answers
        // for, and an ownKeys-driven walk would miss them.
        check('flat asks HasProperty per index, not the key list', () => {
            const log = [];
            const p = new Proxy({length: 2}, {
                has(t, k) { log.push('has:' + String(k)); return k === '0'; },
                get(t, k, r) { log.push('get:' + String(k)); return k === 'length' ? 2 : (k === '0' ? 'found' : undefined); },
            });
            return Array.prototype.flat.call(p).join(',') === 'found' &&
                log.join(',') === 'get:length,has:0,get:0,has:1';
        });
    )JS");
    const std::string failed_5 = js.eval("failures.join('\\n')").to_string();
    if (!failed_5.empty()) std::cerr << "1416 flat failures:\n" << failed_5 << "\n";
    assert(failed_5.empty());
    // ---- proxy_followthrough_hasinstance_and_getfunctionrealm ----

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

        // OrdinaryHasInstance walks [[GetPrototypeOf]] step by step: an error
        // a getPrototypeOf trap throws is the walk's answer, at the first
        // step or any later one.
        check('instanceof lets a getPrototypeOf trap error out', () => {
            const o = new Proxy({}, { getPrototypeOf() { throw new TypeError('E'); } });
            const o2 = Object.create(o);
            const f = function () {};
            let first = null, later = null;
            try { f[Symbol.hasInstance](o); } catch (e) { first = e.message; }
            try { f[Symbol.hasInstance](o2); } catch (e) { later = e.message; }
            return first === 'E' && later === 'E';
        });
        check('the operator path throws the same', () => {
            const o = new Proxy({}, { getPrototypeOf() { throw new TypeError('E'); } });
            const f = function () {};
            try { o instanceof f; return false; } catch (e) { return e instanceof TypeError && e.message === 'E'; }
        });
        check('instanceof still answers through proxy chains that answer', () => {
            const proto = {marker: 1};
            const o = new Proxy(Object.create(proto), {});
            const f = function () {};
            f.prototype = proto;
            return o instanceof f;
        });
        check('a revoked proxy in the chain refuses the walk', () => {
            const {proxy, revoke} = Proxy.revocable({}, {});
            const child = Object.create(proxy);
            const f = function () {};
            f.prototype = {};
            revoke();
            try { child instanceof f; return false; } catch (e) { return e instanceof TypeError; }
        });
        // GetFunctionRealm (§7.3.36 step 4.a) reads the handler slot before
        // the target: `new f()` of a proxy revoked in its own get trap throws
        // with the nameless-slot sentence, after the prototype get has run.
        check('a construct revoked in its own get trap throws', () => {
            const handle = Proxy.revocable(function () {}, { get() { handle.revoke(); } });
            const f = handle.proxy;
            return throwsMsg(() => { new f(); },
                "Cannot perform 'undefined' on a proxy that has been revoked");
        });
        check('a plainly revoked constructor refuses with the construct sentence', () => {
            const handle = Proxy.revocable(function () {}, {});
            const f = handle.proxy;
            handle.revoke();
            return throwsMsg(() => { new f(); },
                "Cannot perform 'construct' on a proxy that has been revoked");
        });
        check('a proxy construct answers prototype through the get trap', () => {
            const gets = [];
            function F() { this.on = true; }
            const p = new Proxy(F, { get(t, k, r) { gets.push(String(k)); return Reflect.get(t, k, r); } });
            const made = new p();
            return made.on === true && gets.includes('prototype');
        });
        // Revocation that happens *after* the prototype read is too late for
        // the default: the walk is already answered.
        check('a trap that revokes after answering prototype still builds', () => {
            const handle = Proxy.revocable(function () {}, {
                get(t, k, r) { const v = Reflect.get(t, k, r); if (k === 'prototype') handle.revoke(); return v; },
            });
            const f = handle.proxy;
            const made = new f();
            return made instanceof Object;
        });
    )JS");
    const std::string failed_6 = js.eval("failures.join('\\n')").to_string();
    if (!failed_6.empty()) std::cerr << "1416 hasinstance failures:\n" << failed_6 << "\n";
    assert(failed_6.empty());
    // ---- proxy_followthrough_reverse_exchanges_pairs_only ----

    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }

        // reverse's four branches: a pair the object has is exchanged with
        // one; an exchange of two absent places asks nothing of them. The
        // trap log is the observable difference.
        function StopReverse() {}
        check('reverse of a proxy writes and deletes exactly as the walk says', () => {
            const target = {0: 'zero', 2: 'two', length: 5};
            const traps = [];
            const p = new Proxy(target, {
                has(t, pk) { traps.push('Has:' + String(pk)); return Reflect.has(t, pk); },
                get(t, pk, r) { traps.push('Get:' + String(pk)); return Reflect.get(t, pk, r); },
                set(t, pk, v, r) { traps.push('Set:' + String(pk)); return Reflect.set(t, pk, v, r); },
                deleteProperty(t, pk) { traps.push('Delete:' + String(pk)); return Reflect.deleteProperty(t, pk); },
            });
            Array.prototype.reverse.call(p);
            // Pair (0, 4): the lower place exists, the upper does not → the
            // lower is deleted and the upper takes its value. Pair (1, 3):
            // both absent → nothing but the two Has. The middle place of an
            // odd length is not asked at all (the walk stops at middle).
            return traps.join(' ') ===
                'Get:length Has:0 Get:0 Has:4 Delete:0 Set:4 Has:1 Has:3' &&
                target[0] === undefined && target[4] === 'zero' && target[2] === 'two';
        });
        check('a length past 2**53 is clamped to 2**53 - 1', () => {
            const traps = [];
            const arrayLike = {
                0: 'zero',
                2: 'two',
                get 4() { throw new StopReverse(); },
                9007199254740987: '2**53-5',
                9007199254740990: '2**53-2',
                length: 2 ** 53 + 2,
            };
            const p = new Proxy(arrayLike, {
                has(t, pk) { traps.push('Has:' + String(pk)); return Reflect.has(t, pk); },
                get(t, pk, r) { traps.push('Get:' + String(pk)); return Reflect.get(t, pk, r); },
                set(t, pk, v, r) { traps.push('Set:' + String(pk)); return Reflect.set(t, pk, v, r); },
                deleteProperty(t, pk) { traps.push('Delete:' + String(pk)); return Reflect.deleteProperty(t, pk); },
                getOwnPropertyDescriptor(t, pk) { traps.push('GetOwnPropertyDescriptor:' + String(pk)); return Reflect.getOwnPropertyDescriptor(t, pk); },
                defineProperty(t, pk, d) { traps.push('DefineProperty:' + String(pk)); return Reflect.defineProperty(t, pk, d); },
            });
            try { Array.prototype.reverse.call(p); return false; } catch (e) {
                if (!(e instanceof StopReverse)) return false;
            }
            // The length clamps to 2**53 - 1 (ToLength), the pairs exchange
            // only the places that exist, and the walk dies on the get of 4.
            return traps.join('\n') === [
                'Get:length',
                'Has:0', 'Get:0', 'Has:9007199254740990', 'Get:9007199254740990',
                'Set:0', 'GetOwnPropertyDescriptor:0', 'DefineProperty:0',
                'Set:9007199254740990', 'GetOwnPropertyDescriptor:9007199254740990', 'DefineProperty:9007199254740990',
                'Has:1', 'Has:9007199254740989',
                'Has:2', 'Get:2', 'Has:9007199254740988', 'Delete:2',
                'Set:9007199254740988', 'GetOwnPropertyDescriptor:9007199254740988', 'DefineProperty:9007199254740988',
                'Has:3', 'Has:9007199254740987', 'Get:9007199254740987',
                'Set:3', 'GetOwnPropertyDescriptor:3', 'DefineProperty:3', 'Delete:9007199254740987',
                'Has:4', 'Get:4',
            ].join('\n') &&
                arrayLike[0] === '2**53-2' && arrayLike[3] === '2**53-5' &&
                arrayLike[9007199254740988] === 'two' && arrayLike[9007199254740990] === 'zero';
        });
        check('reverse of a plain proxy of an array still reverses', () => {
            const p = new Proxy([1, 2, 3], {
                get(t, k) { return k === 'length' ? 3 : t[k]; },
                set(t, k, v) { t[k] = v; return true; },
            });
            Array.prototype.reverse.call(p);
            return p[0] === 3 && p[2] === 1;
        });
    )JS");
    const std::string failed_7 = js.eval("failures.join('\\n')").to_string();
    if (!failed_7.empty()) std::cerr << "1416 reverse failures:\n" << failed_7 << "\n";
    assert(failed_7.empty());
}
