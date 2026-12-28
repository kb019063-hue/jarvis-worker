// `Object.values` and `Object.entries` ask each key's descriptor as they reach it.
//
// §20.1.2.22 and §20.1.2.23 both answer through §7.3.24 (a Note in the spec
// calls it `EnumerableOwnProperties`): take the `[[OwnPropertyKeys]]` list, and
// then for each key in turn run `[[GetOwnProperty]]` **and** read the value.
// The list is a snapshot; the descriptor is not, and the read is where a getter
// can change the rest of the list.
//
// This engine took the list and then read every key of it without asking again,
// so a getter that changed a later key was ignored:
//
//     Object.entries({ a: 'A', get b() { delete this.c; return 'B'; }, c: 'C' })
//     // Node: [["a","A"],["b","B"]]          engine: [["a","A"],["b","B"],["c",null]]
//
// — and the same for a getter that makes `c` non-enumerable (`c` reported
// anyway), for an array whose getter shrinks its own length (`[["0","z"],["1",null],["2",null]]`),
// and for a `Proxy`-shaped key that is gone by the time it is reached. `null`
// is the engine's own tell: the read of a property that no longer existed.
//
// Both now go through one helper that checks the descriptor before each read.
// What must NOT change: a getter that makes a later key non-configurable but
// still enumerable leaves it in (the descriptor decides, and it is enumerable);
// a getter that *adds* a key adds nothing to the answer (the list was taken);
// `Object.keys` never reads a value at all, so no getter on the object it names
// can move its answer; and a symbol key is never one of the pairs.
//
// Every expected value below is Node v22.22.3's, by running the same statement
// there.
TEST(object_values_and_entries_ask_each_keys_descriptor_as_they_reach_it) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- a getter that deletes a later key -------------------------------
    // The finding, first, because this is the line that fails on the engine as
    // it was: three entries including `["c", null]` instead of two.
    assert(run("var o1 = { a: 'A', get b() { delete this.c; return 'B'; }, c: 'C' }; "
               "JSON.stringify(Object.entries(o1))")
           == R"([["a","A"],["b","B"]])");
    assert(run("var o2 = { a: 'A', get b() { delete this.c; return 'B'; }, c: 'C' }; "
               "JSON.stringify(Object.values(o2))")
           == R"(["A","B"])");

    // ---- a getter that makes a later key non-enumerable ------------------
    // Still there, but not enumerable: §7.3.24 asks the descriptor and skips
    // it. The engine reported it, reading a value it should not have read.
    assert(run("var o3 = { a: 'A', get b() { Object.defineProperty(this, 'c', { enumerable: false }); return 'B'; }, c: 'C' }; "
               "JSON.stringify(Object.entries(o3))")
           == R"([["a","A"],["b","B"]])");
    assert(run("var o4 = { a: 'A', get b() { Object.defineProperty(this, 'c', { enumerable: false }); return 'B'; }, c: 'C' }; "
               "JSON.stringify(Object.values(o4))")
           == R"(["A","B"])");

    // ---- but non-configurable and still enumerable stays -----------------
    // The other side of the same check: the question is `enumerable`, so a
    // getter that only makes the key non-configurable changes nothing.
    assert(run("var o5 = { a: 'A', get b() { Object.defineProperty(this, 'c', { configurable: false }); return 'B'; }, c: 'C' }; "
               "JSON.stringify(Object.entries(o5))")
           == R"([["a","A"],["b","B"],["c","C"]])");

    // ---- an array whose getter shrinks its own length --------------------
    // An array's indices are properties too, so the same rule reaches them:
    // `length = 1` inside the getter for index 0 leaves one entry, not three
    // with two `null`s.
    assert(run("var arr = [1, 2, 3]; "
               "Object.defineProperty(arr, '0', { get: function () { arr.length = 1; return 'z'; }, configurable: true }); "
               "JSON.stringify(Object.entries(arr))")
           == R"([["0","z"]])");
    assert(run("var arr2 = [1, 2, 3]; "
               "Object.defineProperty(arr2, '0', { get: function () { arr2.length = 1; return 'z'; }, configurable: true }); "
               "JSON.stringify(Object.values(arr2))")
           == R"(["z"])");

    // ---- a key the getter adds is not in the answer ----------------------
    // The list was taken before the read, so a new key cannot appear in it.
    assert(run("JSON.stringify(Object.entries({ a: 'A', get b() { this.z = 1; return 'B'; } }))")
           == R"([["a","A"],["b","B"]])");
    // A value the getter *changes* is read at its turn, so it is seen.
    assert(run("JSON.stringify(Object.values({ a: 1, get b() { this.c = 9; return 2; }, c: 3 }))")
           == "[1,2,9]");

    // ---- a getter that deletes itself ------------------------------------
    // The key being read is already in hand, so it stays; the next one is not
    // touched by this getter.
    assert(run("JSON.stringify(Object.entries({ get a() { delete this.a; return 1; }, b: 2 }))")
           == R"([["a",1],["b",2]])");

    // ---- `Object.keys` never reads, so no getter moves it ----------------
    // The same object that gives two entries gives three keys, and that is
    // right: §20.1.2.17 filters the key list and stops there.
    assert(run("var o6 = { a: 'A', get b() { delete this.c; return 'B'; }, c: 'C' }; "
               "JSON.stringify(Object.keys(o6))")
           == R"(["a","b","c"])");

    // ---- a symbol key is not one of the pairs ----------------------------
    assert(run("var s = Symbol('k'); var o7 = { a: 1 }; o7[s] = 2; "
               "JSON.stringify([Object.values(o7), Object.entries(o7)])")
           == R"([[1],[["a",1]]])");

    // ---- the order, and what is not own ----------------------------------
    // Integer keys ascending then creation order, as `[[OwnPropertyKeys]]`
    // gives them; an inherited property is not own and never was.
    assert(run("JSON.stringify(Object.entries({ 2: 'b', 1: 'a', z: 'c', y: 'd' }))")
           == R"([["1","a"],["2","b"],["z","c"],["y","d"]])");
    assert(run("var p = { x: 1 }; var c = Object.create(p); c.y = 2; JSON.stringify(Object.entries(c))")
           == R"([["y",2]])");
    assert(run("var o8 = { a: 1 }; Object.defineProperty(o8, 'b', { value: 2, enumerable: false }); "
               "JSON.stringify(Object.entries(o8))")
           == R"([["a",1]])");

    // ---- a throwing getter still stops the answer ------------------------
    // Checking a descriptor before each read must not have swallowed a throw
    // out of the read itself.
    assert(run("try { Object.values({ get a() { throw new RangeError('boom'); } }); 'no throw' } "
               "catch (e) { e.name }")
           == "RangeError");

    // ---- a string receiver -----------------------------------------------
    // `ToObject` first, and its characters are the own enumerable properties.
    assert(run("JSON.stringify([Object.values('ab'), Object.entries('ab')])")
           == R"([["a","b"],[["0","a"],["1","b"]]])");

    // ---- a host object whose own keys are not table entries ---------------
    // The regression this suite was written to catch twice. `element.dataset`
    // is a DOMStringMap: `[[OwnPropertyKeys]]` reports its data attributes
    // through a hook, and there is no property table to hold them. Asking the
    // descriptor of each key in turn therefore answered `undefined` for every
    // one, and `Object.entries(dataset)` came back `[]` while
    // `Object.keys(dataset)` listed them — `dataset.dat` in the DOM corpus
    // caught it. A name the map can read is a name it must describe
    // (HTML §3.2.6.6: writable, enumerable, configurable).
    assert(run("document.body.setAttribute('data-a', '1'); "
               "document.body.setAttribute('data-b-c', '2'); 'ok'")
           == "ok");
    assert(run("Object.keys(document.body.dataset).join(',')") == "a,bC");
    assert(run("JSON.stringify(Object.entries(document.body.dataset))")
           == R"([["a","1"],["bC","2"]])");
    assert(run("JSON.stringify(Object.values(document.body.dataset))")
           == R"(["1","2"])");
    assert(run("var dd = Object.getOwnPropertyDescriptor(document.body.dataset, 'a'); "
               "[dd.enumerable, dd.writable, dd.configurable, dd.value].join(',')")
           == "true,true,true,1");
    // A name that is not a data attribute has no descriptor, and one the
    // attribute list does not carry has none either.
    assert(run("Object.getOwnPropertyDescriptor(document.body.dataset, 'zzz') === undefined")
           == "true");

    // ---- and the delete half of the same host object ---------------------
    // The descriptor says configurable, so `delete` must remove the attribute
    // and not merely forget a name.
    assert(run("delete document.body.dataset.a") == "true");
    assert(run("[document.body.hasAttribute('data-a'), typeof document.body.dataset.a].join()")
           == "false,undefined");
    assert(run("JSON.stringify(Object.entries(document.body.dataset))")
           == R"([["bC","2"]])");
}
