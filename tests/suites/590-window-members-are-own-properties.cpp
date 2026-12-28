// The Window interface's members are own properties of the window, and the
// four [LegacyUnforgeable] ones cannot be deleted.
//
// Web IDL §3.6.3 gives a [Global] interface's members to the instance: the
// interface setup used to leave them on `Window.prototype`, where a delete of
// the window's own name left the prototype still answering it. That was the
// shape behind Phase 436's remaining clause — `delete globalThis.document`
// answered `true` and `document` still resolved, because the page `document`
// was a binding of the global environment record and an accessor of the
// prototype at once, and the delete removed only the binding half.
//
// The members are own properties now, the three names the global scope also
// held (`globalThis`, `self`, `window`) and the page `document` left the
// record, and §7.2.2's four [LegacyUnforgeable] accessors — `window`,
// `document`, `location`, `top` — keep the interface's attributes minus the
// Configurable bit, so a delete refuses and the name keeps answering.
//
// Every expected value below was checked against jsdom 29 (this engine's DOM
// oracle) and against the HTML Standard's interface definition.
TEST(window_members_are_own_properties) {
    using namespace litebird;

    TestPage page;
    page.load("<!DOCTYPE html><html><body><div id=\"zz\"></div></body></html>");
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the members moved off the prototype ----------------------------
    // Web IDL §3.6.3: the prototype keeps `constructor` and its `@@toStringTag`
    // and nothing else. This is the assertion the old shape fails first: on
    // the old tree the prototype listed every interface member.
    assert(run("Object.getOwnPropertyNames(Window.prototype).join(',')") == "constructor");
    assert(run("Object.prototype.hasOwnProperty.call(globalThis, 'document')") == "true");
    assert(run("Object.prototype.hasOwnProperty.call(globalThis, 'alert')") == "true");
    assert(run("Object.prototype.hasOwnProperty.call(globalThis, 'crypto')") == "true");

    // ---- the four [LegacyUnforgeable] accessors -------------------------
    // §7.2.2: own accessors, {enumerable: true, configurable: false}; `window`
    // and `document` and `top` are readonly, `location` carries the
    // navigating setter. The getter answers and the identity is the window's.
    assert(run("JSON.stringify((d => [typeof d.get, typeof d.set, d.enumerable, d.configurable])"
               "(Object.getOwnPropertyDescriptor(globalThis, 'document')))") == "[\"function\",\"undefined\",true,false]");
    assert(run("JSON.stringify((d => [typeof d.get, typeof d.set, d.enumerable, d.configurable])"
               "(Object.getOwnPropertyDescriptor(globalThis, 'window')))") == "[\"function\",\"undefined\",true,false]");
    assert(run("JSON.stringify((d => [typeof d.get, typeof d.set, d.enumerable, d.configurable])"
               "(Object.getOwnPropertyDescriptor(globalThis, 'location')))") == "[\"function\",\"function\",true,false]");
    assert(run("JSON.stringify((d => [typeof d.get, typeof d.set, d.enumerable, d.configurable])"
               "(Object.getOwnPropertyDescriptor(globalThis, 'top')))") == "[\"function\",\"undefined\",true,false]");
    assert(run("window.document === document") == "true");
    assert(run("window.window === window") == "true");

    // A delete refuses, and the name still answers afterwards — both halves,
    // because a delete that only refused would leave a descriptor behind and
    // a delete that only severed would leave the name unresolvable.
    assert(run("delete globalThis.document") == "false");
    assert(run("typeof document") == "object");
    assert(run("delete globalThis.top") == "false");
    assert(run("typeof top") == "object");
    assert(run("delete globalThis.location") == "false");
    assert(run("typeof location") == "object");
    assert(run("delete globalThis.window") == "false");
    assert(run("typeof window") == "object");

    // Nor does an assignment detach the accessor: a getter without a setter
    // refuses silently here and throws in strict code.
    assert(run("globalThis.document = 5; typeof document") == "object");
    assert(run("window.document === document") == "true");
    assert(run("(function(){ 'use strict'; try { document = 5; return 'assigned'; }"
               " catch (e) { return e.name; } })()") == "TypeError");

    // The accessor still answers as the accessor it is: the page document's
    // own methods are reachable through it after the collection of pages the
    // suite's neighbours run.
    assert(run("typeof document.getElementById") == "function");
    assert(run("document.getElementById('zz') !== null") == "true");

    // ---- the other members are own and configurable ----------------------
    // Deletable, and gone once deleted — jsdom answers the same.
    assert(run("delete globalThis.alert") == "true");
    assert(run("typeof alert") == "undefined");
    assert(run("delete globalThis.history") == "true");
    assert(run("typeof history") == "undefined");
    assert(run("typeof crypto") == "object");

    // ---- `globalThis` is an own data property ----------------------------
    // §19.1.5: {writable: true, enumerable: false, configurable: true}, and
    // Node answers `true` to `delete globalThis.globalThis`. It used to be a
    // binding of the record that only `hasOwnProperty` saw.
    assert(run("JSON.stringify((d => [typeof d.value === 'object', d.writable, d.enumerable, d.configurable])"
               "(Object.getOwnPropertyDescriptor(globalThis, 'globalThis')))") == "[true,true,false,true]");
    assert(run("Object.getOwnPropertyDescriptor(globalThis, 'globalThis').value === globalThis") == "true");
    assert(run("delete globalThis.globalThis") == "true");
    assert(run("typeof globalThis") == "undefined");
    // The unforgeable pair is unmoved by deleting `globalThis`: the delete
    // took a data property and nothing else.
    assert(run("typeof window") == "object");
    assert(run("typeof document") == "object");

    // ---- a script's declaration takes a moved member's name over --------
    // §8.1.1.6.1: a `var` replaces a configurable own property of the global
    // object whatever kind it is. The interface's members are configurable
    // (save the four), so a page's `var closed` counts its iterator exactly
    // as it would where no member stood in front of the name — the shape
    // suites 404/431/436 call Node-like.
    assert(run("var closed = 0; typeof closed") == "number");
    assert(run("var closed = 0; closed") == "0");
    assert(run("function history() { return 9; } history()") == "9");
}
