// Phase 1371, finding 1371: WeakRef and FinalizationRegistry did not exist, and
// the weak-entry pass they stand on lost two things a page still held. A weak
// key that is a native or a bound function had no cell for the collector to
// ask about, so its entry went at the first collection; and a bound function
// reached only through a WeakMap value kept its target and its `this`
// unmarked, so `this` came back empty. Every answer here is Node v22.22.3's.

namespace {
void expect1371(JsInterpreter& js, const char* what, const std::string& src, const std::string& want) {
    const std::string got = js.eval(src).to_string();
    if (got != want) {
        std::fprintf(stderr, "      [1371] %s\n        got:  %s\n        want: %s\n",
                     what, got.c_str(), want.c_str());
    }
    assert(got == want);
}

/// The job is over: what it kept alive is let go, and the cleanup tasks the
/// next collection posts are run.
void next_job1371() {
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(20));
}
} // namespace

TEST(weakref_and_finalization_registry) {
    JsInterpreter js;

    // ---- what the weak collections lost ------------------------------------
    js.eval(R"JS(
var wm = new WeakMap(), ws = new WeakSet(), key = {}, boundKey = (function () {}).bind({});
wm.set(Math.max, 1); wm.set(Map, 2); wm.set(boundKey, 3); ws.add(Math.min);
wm.set(key, (function () { return JSON.stringify(this); }).bind({ x: [5, { y: 6 }] }));
)JS");
    next_job1371();
    expect1371(js, "native and bound functions stay as weak keys", R"JS((gc(), gc(),
    [wm.get(Math.max), wm.get(Map), wm.get(boundKey), ws.has(Math.min)].join()))JS", "1,2,3,true");
    expect1371(js, "a bound function as a value keeps its this", "wm.get(key)()", "{\"x\":[5,{\"y\":6}]}");

    // ---- the interfaces ----------------------------------------------------
    js.eval(R"JS(
function said(f) { try { return String(f()); } catch (e) { return e.name + ': ' + e.message; } }
function attrs(o, k) {
    var d = Object.getOwnPropertyDescriptor(o, k);
    return [d.writable, d.enumerable, d.configurable].map(Number).join('');
}
var fr = new FinalizationRegistry(function () {});
)JS");
    expect1371(js, "neither can be called", "said(() => WeakRef({})) + '|' + said(() => FinalizationRegistry(() => 1))",
               "TypeError: Constructor WeakRef requires 'new'|"
               "TypeError: Constructor FinalizationRegistry requires 'new'");
    expect1371(js, "what cannot be held weakly",
               "[undefined, null, 1, 's', Symbol.for('a')].map(v => said(() => new WeakRef(v)))"
               ".filter(m => m !== 'TypeError: WeakRef: invalid target').length", "0");
    expect1371(js, "a symbol that is not registered can",
               "[Symbol('q'), Symbol.iterator].map(s => new WeakRef(s).deref() === s).join()", "true,true");
    expect1371(js, "the refusals of a registry", R"JS([
    said(() => new FinalizationRegistry({})), said(() => fr.register(1, 1)), said(() => fr.register(key, key)),
    said(() => fr.register(key, 1, null)), said(() => fr.unregister()), said(() => fr.unregister(key))].join('|'))JS",
               "TypeError: FinalizationRegistry: cleanup must be callable|"
               "TypeError: FinalizationRegistry.prototype.register: invalid target|"
               "TypeError: FinalizationRegistry.prototype.register: target and holdings must not be same|"
               "TypeError: Invalid unregisterToken ('null')|TypeError: Invalid unregisterToken ('undefined')|false");
    expect1371(js, "a receiver of another kind is refused", R"JS([
    () => WeakRef.prototype.deref.call(fr), () => fr.register.call(wm, {}, 1), () => fr.unregister.call({}, key)]
    .map(f => said(f).split(':')[0]).join())JS", "TypeError,TypeError,TypeError");
    expect1371(js, "names, lengths and attributes", R"JS([
    WeakRef.length, FinalizationRegistry.length, fr.register.length, fr.unregister.length,
    attrs(WeakRef, 'prototype'), attrs(WeakRef.prototype, 'constructor'),
    attrs(WeakRef.prototype, Symbol.toStringTag), String(new WeakRef(key)), String(fr)].join())JS",
               "1,1,2,1,000,101,001,[object WeakRef],[object FinalizationRegistry]");
    expect1371(js, "a subclass", R"JS((function () {
    class W extends WeakRef { same(o) { return this.deref() === o; } }
    var w = new W(key);
    return [w.same(key), w instanceof W, w instanceof WeakRef].join();
})())JS", "true,true,true");

    // ---- how long a target lives ---------------------------------------------
    js.eval("var ref, held = new WeakRef(key);"
            "(function () { ref = new WeakRef({ a: 1 }); })();");
    expect1371(js, "a collection in the job that made it changes nothing",
               "(function () { var r; (function () { r = new WeakRef({}); })(); gc(); gc();"
               " return r.deref() !== undefined; })()", "true");
    next_job1371();
    expect1371(js, "after the job only a target held elsewhere is left",
               "(gc(), [ref.deref() === undefined, held.deref() === key].join())", "true,true");
    js.eval("(function () { ref = new WeakRef({ b: 1 }); })();");
    next_job1371();
    expect1371(js, "a read keeps the target for the job it is in",
               "(function () { (function () { ref.deref(); })(); gc(); gc(); return ref.deref().b; })()", "1");
    next_job1371();
    expect1371(js, "and no longer", "(gc(), String(ref.deref()))", "undefined");

    // ---- cleanup callbacks -----------------------------------------------------
    js.eval(R"JS(
var got = [], token = {}, live = {};
var reg = new FinalizationRegistry(function (h) { got.push(typeof h === 'object' ? JSON.stringify(h) : h); });
(function () {
    reg.register({}, 'object'); reg.register(function () {}, 'function');
    reg.register((function () {}).bind({}), 'bound'); reg.register({}, { deep: [1, { q: 2 }] }, {});
    var own = {}; reg.register(own, 'own token', own);
    reg.register({}, 'taken out', token); reg.register({}, 'taken out too', token);
    reg.register(live, 'never'); reg.register(Math.max, 'never');
})();
)JS");
    expect1371(js, "unregister takes every cell of the token", "[reg.unregister(token), reg.unregister(token)].join()",
               "true,false");
    next_job1371();
    expect1371(js, "a callback does not run inside the script that collects", "(gc(), gc(), got.length)", "0");
    next_job1371();
    expect1371(js, "one callback for each dead target, with what was held", "got.sort().join('|')",
               "bound|function|object|own token|{\"deep\":[1,{\"q\":2}]}");
    next_job1371();
    expect1371(js, "and each of them once", "(gc(), got.length)", "5");

    js.eval("got = []; (function () { reg.register({}, 'untold', token); })();");
    next_job1371();
    expect1371(js, "a dead target nobody was told about can be taken out", "(gc(), reg.unregister(token))", "true");
    next_job1371();
    expect1371(js, "and its callback does not run", "got.length", "0");

    // A callback that throws costs its own cell and no other.
    js.eval("got = []; var bad = new FinalizationRegistry(function (h) { got.push(h); if (h === 2) throw new Error('b'); });"
            "(function () { for (var i = 1; i < 5; i++) bad.register({}, i); })();");
    next_job1371();
    js.eval("gc()");
    next_job1371();
    expect1371(js, "the cells after one that throws are told too", "got.join()", "1,2,3,4");

    // The registry itself is garbage: no callback, and nothing left behind.
    expect1371(js, "a dead registry leaves nothing", R"JS((function () {
    var base = gc().alive_cells;
    (function () {
        var r = new FinalizationRegistry(function () { got.push('dead'); });
        for (var i = 0; i < 500; i++) r.register({ i: i }, { h: i }, {});
        r.register({}, r);
    })();
    return gc().alive_cells - base;
})())JS", "0");
    next_job1371();
    expect1371(js, "and says nothing", "got.join()", "1,2,3,4");

    // ---- a worker has its own of both ------------------------------------------
    TestPage page;
    expect1371(page.js, "both are globals like Map", R"JS(['Map', 'WeakRef', 'FinalizationRegistry'].map(function (n) {
    var d = Object.getOwnPropertyDescriptor(globalThis, n);
    return [d.writable, d.enumerable, d.configurable].map(Number).join('');
}).join())JS", "101,101,101");
    page.js.eval(R"JS(var source = `
var got = [], ref, key = {}, live = new WeakRef(key), fr = new FinalizationRegistry(function (h) { got.push(h); });
(function () { var o = {}; ref = new WeakRef(o); fr.register(o, 'told'); })();
var first = ref.deref() !== undefined, turns = 0;
setTimeout(function again() {
    for (var i = 0, junk = []; i < 20000; i++) junk.push({ i: i });
    if (typeof gc === 'function') gc();
    if (!got.length && ++turns < 200) return setTimeout(again, 1);
    postMessage([first, String(ref.deref()), got.join(), live.deref() === key].join('|'));
}, 1);
`;)JS");
    page.js.eval("var reply = '', worker = new Worker('data:text/javascript,' + encodeURIComponent(source));"
                 "worker.onmessage = function (e) { reply = e.data; };"
                 "worker.onerror = function (e) { reply = 'error: ' + e.message; };");
    const auto start = std::chrono::steady_clock::now();
    while (page.js.eval("reply").to_string().empty() &&
           std::chrono::steady_clock::now() - start < std::chrono::seconds(30)) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    expect1371(page.js, "in a worker", "reply", "true|undefined|told|true");
}
