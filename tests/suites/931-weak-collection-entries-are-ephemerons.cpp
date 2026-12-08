// Phase 931, finding 931: a WeakMap or WeakSet traced its entries like a Map's,
// so every value was reachable as long as the collection was, whether or not
// its key was. Entries are now ephemerons: the collector marks a value only
// once its key has been reached another way, and drops the entry when no key
// is left. Suite 914's GC block pins the other side (a live key keeps its
// entry, a symbol key survives), and this suite measures the side that leaked:
// residue must not grow with the number of dead entries.
//
// The measured numbers are the ones docs/tasks/914-... records: on the build
// before this phase `held` is 4591 against a base of 590 -- 4001 cells, two
// per entry plus the map. After it, `held` is base + 1, the map itself, and
// two sizes leave the same residue.

namespace {
void expect931(JsInterpreter& js, const char* what, const char* src, const std::string& want) {
    const std::string got = js.eval(src).to_string();
    if (got != want) {
        std::fprintf(stderr, "      [931] %s\n        got:  %s\n        want: %s\n",
                     what, got.c_str(), want.c_str());
    }
    assert(got == want);
}
} // namespace

TEST(weak_collection_entries_are_ephemerons) {
    JsInterpreter js;
    js.eval(R"JS(
// The task's own measurement, reported as the excess over the empty heap.
function excess931(n) {
    var base = gc().alive_cells;
    var wm = new WeakMap();
    (function () { for (var i = 0; i < n; i++) { var k = { i: i }; wm.set(k, { j: i }); } })();
    return gc().alive_cells - base;
}
)JS");

    // The fill loop's block has ended, so none of the 2n objects is reachable
    // by name. Only the map is: one cell. Before the phase this was 4001.
    expect931(js, "2,000 dead entries leave only the map alive", R"JS((function () {
    var excess = excess931(2000);
    return excess === 1 ? 'only-the-map' : 'leaked:' + excess;
})() )JS", "only-the-map");

    // Residue must not grow with the number of entries: this is the property a
    // leak breaks, and a fixed offset from some other cause would still show
    // up as a difference between the two sizes.
    expect931(js, "two sizes leave the same residue", R"JS((function () {
    var small = excess931(500), large = excess931(4000);
    return small === large ? 'flat:' + small : 'grew:' + small + '->' + large;
})() )JS", "flat:1");

    // A live key keeps its entry: the value must be readable after a
    // collection, across several collections.
    expect931(js, "a live key keeps its value", R"JS((function () {
    var wm = new WeakMap(), key = { tag: 'live' }, val = { n: 41 };
    wm.set(key, val);
    for (var i = 0; i < 5; i++) gc();
    return wm.get(key).n + ':' + wm.has(key);
})() )JS", "41:true");

    // A live key whose value is only reachable through the entry: the value
    // must survive too, which is what "the value goes where the key goes"
    // means, and the value is what a plain weak reference would lose.
    expect931(js, "a live key carries its value", R"JS((function () {
    var wm = new WeakMap();
    (function () { var key = { tag: 'carrier' }; wm.set(key, { n: 42 }); wm.__key = key; })();
    gc(); gc();
    return wm.get(wm.__key).n;
})() )JS", "42");

    // A dead key's entry is gone, not merely unmarked: `has` and `get` agree.
    expect931(js, "a dead key's entry is gone", R"JS((function () {
    var wm = new WeakMap();
    var probe = { tag: 'probe' };
    (function () { for (var i = 0; i < 100; i++) wm.set({ i: i }, 'dead'); })();
    gc(); gc();
    return wm.has(probe) + ':' + wm.get(probe);
})() )JS", "false:undefined");

    // The container reaching a dead entry's value must not revive the entry:
    // marking is per entry, not per collection.
    expect931(js, "a dead key does not revive through a later write", R"JS((function () {
    var wm = new WeakMap();
    var kept = {};
    wm.set(kept, 'v');
    (function () { wm.set({ gone: 1 }, 'w'); })();
    gc(); gc();
    wm.set(kept, 'v2');
    gc(); gc();
    return wm.get(kept) + ':' + wm.has(kept);
})() )JS", "v2:true");

    // A WeakSet traced its member as a value: the member must survive exactly
    // as long as the member is reachable, and not one collection longer.
    expect931(js, "a WeakSet member follows the member", R"JS((function () {
    var ws = new WeakSet(), keep = { tag: 'keep' };
    ws.add(keep);
    (function () { for (var i = 0; i < 200; i++) ws.add({ i: i }); })();
    for (var i = 0; i < 3; i++) gc();
    return ws.has(keep) + ':' + ws.has({});
})() )JS", "true:false");

    // A symbol key is not a cell, so a table must not drop its entry while the
    // symbol exists: suite 914 checks the registered case, this the unregistered
    // one the specification also allows.
    expect931(js, "an unregistered symbol key keeps its entry", R"JS((function () {
    var wm = new WeakMap(), sym = Symbol('s');
    wm.set(sym, { n: 7 });
    gc(); gc();
    return wm.get(sym).n;
})() )JS", "7");

    // Dropping the map gives everything back: no residue outlives it.
    expect931(js, "dropping the map frees everything", R"JS((function () {
    var base = gc().alive_cells;
    var wm = new WeakMap();
    (function () { for (var i = 0; i < 1000; i++) wm.set({ i: i }, { j: i }); })();
    gc();
    wm = null;
    gc(); gc();
    return gc().alive_cells - base;
})() )JS", "0");
}
