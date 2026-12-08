// Phase 914, finding 914: `new WeakMap(iterable)` and `new WeakSet(iterable)`
// wrote native storage directly — ignoring an own or prototype `set`/`add`,
// never checking IsCallable, checking weak keys before reading entry "1", and
// dropping new.target's object. Weak collections also refused non-registered
// Symbol keys (ES2023 CanBeHeldWeakly), `getOrInsertComputed` checked its
// callback only on a miss and passed -0 uncanonicalised, `Map.groupBy` checked
// its callback only on an element, and four intrinsic descriptors were off.
//
// Constructor, weak-key, groupBy and descriptor answers were compared line for
// line with Node v22.22.3 (25 probe lines identical; `main` at 08cf868 differed
// on 16). `getOrInsertComputed` is not in Node v22.22.3: its blocks pin
// test262's own cases (built-ins/{Map,WeakMap}/prototype/getOrInsertComputed).
// test262 built-ins/{Map,Set,WeakMap,WeakSet}: 735 -> 783 of 813 (+48, -0).

namespace {
void expect914(JsInterpreter& js, const char* what, const char* src, const std::string& want) {
    const std::string got = js.eval(src).to_string();
    if (got != want) {
        std::fprintf(stderr, "      [914] %s\n        got:  %s\n        want: %s\n",
                     what, got.c_str(), want.c_str());
    }
    assert(got == want);
}

constexpr const char* kPrelude914 = R"JS(
function errName914(f) {
    try { f(); return 'no-throw'; }
    catch (e) { return e && e.name === 'Expected914' ? 'Expected914' : (e && e.constructor ? e.constructor.name : String(e)); }
}
function Expected914(m) { this.name = 'Expected914'; this.message = m || ''; }
Expected914.prototype = Object.create(Error.prototype);
Expected914.prototype.constructor = Expected914;
function restore914(proto, key, body) {
    var d = Object.getOwnPropertyDescriptor(proto, key);
    try { return body(); } finally { Object.defineProperty(proto, key, d); }
}
function checkAdder914(C, m) {
    var P = C.prototype;
    var first = restore914(P, m, function () {
        var gets = 0;
        Object.defineProperty(P, m, { configurable: true, get: function () { gets++; throw new Expected914('get'); } });
        new C(); new C(null); new C(undefined);
        var empty = errName914(function () { new C([]); });
        return gets + ',' + empty;
    });
    var order = restore914(P, m, function () {
        P[m] = null;
        var touched = 0, src = {};
        Object.defineProperty(src, Symbol.iterator, { get: function () { touched++; return function () {}; } });
        var bad = errName914(function () { new C(src); });
        new C();
        return bad + ':' + touched;
    });
    return first + ',' + order;
}
function checkDerived914(C) {
    var m = C === WeakMap ? 'set' : 'add', calls = 0;
    function Alt() {}
    Alt.prototype = Object.create(C.prototype);
    Alt.prototype[m] = function () { calls++; return C.prototype[m].apply(this, arguments); };
    var k = {}, r = Reflect.construct(C, [C === WeakMap ? [[k, 7]] : [k]], Alt);
    var slot = C === WeakMap ? C.prototype.get.call(r, k) === 7 : C.prototype.has.call(r, k);
    class Sub extends C {}
    var s = new Sub();
    return (Object.getPrototypeOf(r) === Alt.prototype) + ',' + slot + ',' + calls + ',' + (s instanceof Sub) + ',' + (s instanceof C);
}
)JS";
} // namespace

TEST(weak_collection_constructors_upsert_and_weak_symbols_follow_the_protocol) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(kPrelude914);

    // 1. Adder lookup: skipped for undefined/null/no argument, read once for an
    //    iterable, checked for IsCallable before GetIterator is asked.
    expect914(js, "WeakMap adder lookup and IsCallable order",
              "checkAdder914(WeakMap, 'set')", "1,Expected914,TypeError:0");
    expect914(js, "WeakSet adder lookup and IsCallable order",
              "checkAdder914(WeakSet, 'add')", "1,Expected914,TypeError:0");

    // 2. Overrides run per entry with the new instance as receiver, for object,
    //    fresh-symbol and well-known-symbol keys, and close the iterator once
    //    when they throw (even on an item `add`/`set` itself would reject).
    expect914(js, "WeakMap override and close", R"JS(
(function () {
    return restore914(WeakMap.prototype, 'set', function () {
        var orig = WeakMap.prototype.set, seen = [], map;
        WeakMap.prototype.set = function (k, v) { seen.push([this, k, v, arguments.length]); return orig.call(this, k, v); };
        var o = {}, s = Symbol('d');
        map = new WeakMap([[o, 42], [s, 43], [Symbol.hasInstance, 44]]);
        var ok = seen.length === 3 && seen.every(function (r) { return r[0] === map && r[3] === 2; }) &&
                 seen[0][1] === o && seen[0][2] === 42 && seen[1][1] === s && seen[1][2] === 43 &&
                 seen[2][1] === Symbol.hasInstance && seen[2][2] === 44 &&
                 map.get(o) === 42 && map.get(s) === 43 && map.get(Symbol.hasInstance) === 44;
        var closed = 0, it = {};
        WeakMap.prototype.set = function () { throw new Expected914('set'); };
        it[Symbol.iterator] = function () {
            return { next: function () { return { value: [], done: false }; },
                     return: function () { closed++; return {}; } };
        };
        return ok + ',' + errName914(function () { new WeakMap(it); }) + ',' + closed;
    });
})()
)JS", "true,Expected914,1");

    expect914(js, "WeakSet override and close", R"JS(
(function () {
    return restore914(WeakSet.prototype, 'add', function () {
        var orig = WeakSet.prototype.add, seen = [], set;
        WeakSet.prototype.add = function (v) { seen.push([this, v, arguments.length]); return orig.call(this, v); };
        var o = {}, s = Symbol('d');
        set = new WeakSet([o, s, Symbol.hasInstance]);
        var ok = seen.length === 3 && seen.every(function (r) { return r[0] === set && r[2] === 1; }) &&
                 seen[0][1] === o && seen[1][1] === s && seen[2][1] === Symbol.hasInstance &&
                 set.has(o) && set.has(s) && set.has(Symbol.hasInstance);
        var closed = 0, it = {};
        WeakSet.prototype.add = function () { throw new Expected914('add'); };
        it[Symbol.iterator] = function () {
            return { next: function () { return { value: null, done: false }; },
                     return: function () { closed++; return {}; } };
        };
        return ok + ',' + errName914(function () { new WeakSet(it); }) + ',' + closed;
    });
})()
)JS", "true,Expected914,1");

    // 3. AddEntriesFromIterable order: "0", then "1", then adder; a throwing "1"
    //    beats weak-key rejection; a primitive entry is a TypeError; both close.
    expect914(js, "WeakMap entry read order and abrupt completion", R"JS(
(function () {
    return restore914(WeakMap.prototype, 'set', function () {
        var log = [], orig = WeakMap.prototype.set;
        WeakMap.prototype.set = function (k, v) { log.push('set:' + v); return orig.call(this, k, v); };
        var entry = {}, n = 0, it = {};
        Object.defineProperty(entry, '0', { get: function () { log.push('get0'); return {}; } });
        Object.defineProperty(entry, '1', { get: function () { log.push('get1'); return 'v'; } });
        it[Symbol.iterator] = function () {
            return { next: function () { log.push('next'); return n++ ? { done: true } : { value: entry, done: false }; } };
        };
        new WeakMap(it);
        WeakMap.prototype.set = orig;
        function runAbrupt(badEntry) {
            var closed = 0, src = {};
            src[Symbol.iterator] = function () {
                return { next: function () { return { value: badEntry, done: false }; },
                         return: function () { closed++; return {}; } };
            };
            return errName914(function () { new WeakMap(src); }) + ':' + closed;
        }
        var second = ['primitive-key', 'unused'];
        Object.defineProperty(second, '1', { get: function () { throw new Expected914('second'); } });
        return log.join(',') + ' | ' + runAbrupt(second) + ' | ' + runAbrupt(1);
    });
})()
)JS", "next,get0,get1,set:v,next | Expected914:1 | TypeError:1");

    // 4. Derived construction keeps new.target's object, prototype and override.
    expect914(js, "WeakMap derived construction", "checkDerived914(WeakMap)", "true,true,1,true,true");
    expect914(js, "WeakSet derived construction", "checkDerived914(WeakSet)", "true,true,1,true,true");

    // 5. CanBeHeldWeakly: fresh and well-known symbols (by identity, not
    //    description), objects, functions and boxed primitives yes; registered
    //    symbols and primitives throw on mutation and read as absent otherwise.
    expect914(js, "weak symbol identity and lifetime", R"JS(
(function () {
    var wm = new WeakMap(), ws = new WeakSet();
    var a = Symbol('same'), b = Symbol('same');
    wm.set(a, 1); wm.set(b, 2); ws.add(a);
    var before = [wm.get(a), wm.get(b), ws.has(a), ws.has(b)].join(',');
    var del = wm.delete(a);
    var good = [new Number(1), Object(Symbol('x')), function () {}, [], Symbol.iterator, Symbol.toStringTag];
    good.forEach(function (k, i) { wm.set(k, i); ws.add(k); });
    return before + '|' + del + ':' + wm.get(a) + ':' + wm.get(b) + ':' + wm.has(a) + '|' +
           good.every(function (k, i) { return wm.get(k) === i && ws.has(k); });
})()
)JS", "1,2,true,false|true:undefined:2:false|true");

    expect914(js, "non-weakable matrix across every weak method", R"JS(
(function () {
    var out = [];
    [Symbol.for('registered'), 1, '', true, null, undefined, NaN].forEach(function (bad) {
        var wm = new WeakMap(), ws = new WeakSet();
        out.push([
            errName914(function () { wm.set(bad, 1); }), String(wm.get(bad)), wm.has(bad), wm.delete(bad),
            errName914(function () { wm.getOrInsert(bad, 1); }), errName914(function () { wm.getOrInsertComputed(bad, function () { return 1; }); }),
            errName914(function () { ws.add(bad); }), ws.has(bad), ws.delete(bad),
            errName914(function () { new WeakMap([[bad, 1]]); }), errName914(function () { new WeakSet([bad]); })
        ].join(','));
        if (bad === null || bad === undefined) out[out.length - 1] += ',nullish-ctor-ok:' + (new WeakMap(bad).has({}) === false);
    });
    return out.join(' ; ');
})()
)JS",
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError ; "
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError ; "
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError ; "
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError ; "
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError,nullish-ctor-ok:true ; "
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError,nullish-ctor-ok:true ; "
        "TypeError,undefined,false,false,TypeError,TypeError,TypeError,false,false,TypeError,TypeError");

    // 6. getOrInsertComputed (test262 pins; Node v22.22.3 has no oracle):
    //    IsCallable before presence lookup; +0 key to callback; callback's own
    //    same-key writes overwritten; callback args; state after a throw.
    expect914(js, "Map.getOrInsertComputed order, +0 and overwrite", R"JS(
(function () {
    var m = new Map([[1, 'present']]);
    var bads = [1, '', true, undefined, null, {}, [], Symbol()];
    var presentThrows = bads.every(function (b) { return errName914(function () { m.getOrInsertComputed(1, b); }) === 'TypeError'; });
    var missThrows = bads.every(function (b) { return errName914(function () { new Map().getOrInsertComputed(1, b); }) === 'TypeError'; });
    var seenThis = 'unset', seenArgs = -1, canonical = -0;
    m.getOrInsertComputed(-0, function (k) {
        'use strict';
        seenThis = this; seenArgs = arguments.length; canonical = k;
        m.set(0, 'from-callback');
        return 'computed';
    });
    var unCalled = true;
    var keep = m.getOrInsertComputed(1, function () { unCalled = false; return 'other'; });
    var u = new Map();
    u.getOrInsertComputed('u', function () { u.set('u', 1); }); // returns undefined
    return [presentThrows, missThrows, seenThis === undefined, seenArgs, Object.is(canonical, +0),
            m.get(0), m.get(-0), unCalled, keep, u.has('u'), String(u.get('u'))].join(',');
})()
)JS", "true,true,true,1,true,computed,computed,true,present,true,undefined");

    expect914(js, "WeakMap.getOrInsertComputed symbols, gate order and throw state", R"JS(
(function () {
    var m = new WeakMap(), bar = {}, sym = Symbol('a description');
    var presentThrows = [1, '', true, undefined, null, {}, [], Symbol()].every(function (b) {
        m.set(bar, 'foo');
        return errName914(function () { m.getOrInsertComputed(bar, b); }) === 'TypeError';
    });
    var gate = errName914(function () { m.getOrInsertComputed(Symbol.for('r'), null); }) + ',' +
               errName914(function () { m.getOrInsertComputed(42, function () { return 1; }); });
    var thisSeen = 'unset', argCount = 0, arg0 = null;
    m.getOrInsertComputed(sym, function (k) { 'use strict'; thisSeen = this; argCount = arguments.length; arg0 = k; return 5; });
    var o0 = {}, o1 = {}, o2 = {}, o3 = {};
    var w = new WeakMap([[o0, 'zero'], [o1, 'one'], [o2, 'two']]);
    var t1 = errName914(function () { w.getOrInsertComputed(Symbol('3'), function () { throw new Expected914('cb'); }); });
    var s1 = [w.get(o0), w.get(o1), w.get(o2), w.has(o3)].join('/');
    var t2 = errName914(function () { w.getOrInsertComputed(o3, function () { w.set(o1, 'mutated'); throw new Expected914('cb'); }); });
    var s2 = [w.get(o0), w.get(o1), w.get(o2), w.has(o3)].join('/');
    var t3 = errName914(function () { w.getOrInsertComputed(o3, function () { w.set(o3, 'self'); throw new Expected914('cb'); }); });
    var s3 = [w.get(o1), w.get(o3)].join('/');
    var o4 = {};
    w.getOrInsertComputed(o4, function () { w.set(o4, 'inner'); return 'outer'; });
    return [presentThrows, gate, thisSeen === undefined, argCount, arg0 === sym, m.getOrInsertComputed(sym, function () { return 99; }),
            t1, s1, t2, s2, t3, s3, w.get(o4)].join(' | ');
})()
)JS",
        "true | TypeError,TypeError | true | 1 | true | 5 | Expected914 | zero/one/two/false | "
        "Expected914 | zero/mutated/two/false | Expected914 | mutated/self | outer");

    // 7. Map.groupBy validates items and callback before touching @@iterator.
    expect914(js, "Map.groupBy validation, -0 key and close", R"JS(
(function () {
    var touched = 0, src = [];
    Object.defineProperty(src, Symbol.iterator, { get: function () { touched++; return [][Symbol.iterator]; } });
    var checks = [
        errName914(function () { Map.groupBy([], null); }),
        errName914(function () { Map.groupBy([], undefined); }),
        errName914(function () { Map.groupBy(src, {}); }),
        errName914(function () { Map.groupBy(null, function () { return 'k'; }); }),
        errName914(function () { Map.groupBy(undefined, function () { return 'k'; }); })
    ].join(',');
    var g = Map.groupBy(['a', 'bb', 'c'], function (x) { 'use strict'; return this === undefined ? x.length : -1; });
    var zk = Array.from(Map.groupBy([10, 20], function () { return -0; }).keys())[0];
    var closed = 0, it = {};
    it[Symbol.iterator] = function () {
        return { next: function () { return { value: 'x', done: false }; },
                 return: function () { closed++; return {}; } };
    };
    var abrupt = errName914(function () { Map.groupBy(it, function () { throw new Expected914('cb'); }); });
    return checks + '|' + touched + '|' + JSON.stringify(Array.from(g, function (p) { return [p[0], p[1]]; })) +
           '|' + Object.is(zk, +0) + ':' + zk + '|' + abrupt + ':' + closed;
})()
)JS", "TypeError,TypeError,TypeError,TypeError,TypeError|0|[[1,[\"a\",\"c\"]],[2,[\"bb\"]]]|true:0|Expected914:1");

    // 8. Intrinsic descriptors: get size, non-constructor iterator methods, and
    //    non-writable yet configurable @@toStringTag driving @@toString.
    expect914(js, "intrinsic descriptors", R"JS(
(function () {
    var sizes = ['Map', 'Set'].map(function (n) {
        var d = Object.getOwnPropertyDescriptor(globalThis[n].prototype, 'size');
        return [d.get.name, d.get.length, String(d.set), d.enumerable, d.configurable,
                errName914(function () { Reflect.construct(d.get, []); })].join(':');
    }).join('|');
    var me = Map.prototype.entries, sv = Set.prototype.values;
    var iters = [me === Map.prototype[Symbol.iterator], sv === Set.prototype[Symbol.iterator], sv === Set.prototype.keys,
                 errName914(function () { Reflect.construct(me, []); }),
                 errName914(function () { Reflect.construct(Map.prototype[Symbol.iterator], []); }),
                 errName914(function () { Reflect.construct(sv, []); }),
                 errName914(function () { Reflect.construct(Set.prototype[Symbol.iterator], []); }),
                 errName914(function () { Reflect.construct(Set.prototype.keys, []); })].join(':');
    var tags = ['Map', 'Set', 'WeakMap', 'WeakSet'].map(function (n) {
        var P = globalThis[n].prototype;
        var d = Object.getOwnPropertyDescriptor(P, Symbol.toStringTag);
        Function('P', 'P[Symbol.toStringTag] = "Changed";')(P);
        var sloppy = P[Symbol.toStringTag];
        var strict = errName914(function () { 'use strict'; P[Symbol.toStringTag] = 'Changed'; });
        var tag = Object.prototype.toString.call(new globalThis[n]());
        delete P[Symbol.toStringTag];
        var bare = Object.prototype.toString.call(new globalThis[n]());
        Object.defineProperty(P, Symbol.toStringTag, d);
        return [d.value, d.writable, d.enumerable, d.configurable, sloppy, strict, tag, bare,
                Object.prototype.toString.call(new globalThis[n]())].join(':');
    }).join('|');
    return sizes + ' / ' + iters + ' / ' + tags;
})()
)JS",
        "get size:0:undefined:false:true:TypeError|get size:0:undefined:false:true:TypeError / "
        "true:true:true:TypeError:TypeError:TypeError:TypeError:TypeError / "
        "Map:false:false:true:Map:TypeError:[object Map]:[object Object]:[object Map]|"
        "Set:false:false:true:Set:TypeError:[object Set]:[object Object]:[object Set]|"
        "WeakMap:false:false:true:WeakMap:TypeError:[object WeakMap]:[object Object]:[object WeakMap]|"
        "WeakSet:false:false:true:WeakSet:TypeError:[object WeakSet]:[object Object]:[object WeakSet]");

    // 9. Entries held outside the property table still trace symbol and object
    //    keys and values across a collection while the weak container lives.
    {
        js.eval(R"JS(
var keep914 = (function () {
    var wm = new WeakMap(), ws = new WeakSet(), m = new Map();
    function make() {
        var key = { tag: 'obj' }, val = { n: 41 }, sym = Symbol('gc-key'), sval = { n: 42 };
        wm.set(key, val); wm.set(sym, sval); ws.add(key); ws.add(sym);
        m.set(sym, val);
        return { wm: wm, ws: ws, m: m };
    }
    return make();
})();
)JS");
        Heap::default_heap().collect_garbage();
        expect914(js, "traced weak and strong entries survive GC", R"JS(
(function () {
    var wm = keep914.wm, ws = keep914.ws, m = keep914.m;
    var total = 0, seen = 0;
    // `m` keeps its symbol key and value reachable; the same symbol and object
    // values must still be traced inside `wm` and `ws` after collection.
    m.forEach(function (v, sym) {
        seen++;
        if (v.n === 41 && wm.get(sym).n === 42 && ws.has(sym) && typeof sym === 'symbol') total += v.n + wm.get(sym).n;
    });
    var probe = {}, pv = { n: 7 };
    wm.set(probe, pv); ws.add(probe);
    return seen + ':' + total + ':' + wm.get(probe).n + ':' + ws.has(probe) + ':' + wm.has({});
})()
)JS", "1:83:7:true:false");
        js.eval("keep914 = undefined;");
    }
}
