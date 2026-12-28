// `delete name` and `delete globalThis.name` are one [[Delete]].
//
// Phase 431 made the global object's `[[Delete]]` agree with its own
// descriptor: a library global is `{configurable: true}`, so `delete
// globalThis.JSON` answers `true` and takes the name with it. It fixed the
// *property* spelling. The identifier spelling — `delete JSON`, no
// `globalThis` in front — is a second path through the evaluator, and that
// one still asked `Binding::is_deletable`, a flag whose only purpose is
// §19.2.1.1.1's sloppy `eval` `var`. A binding the engine created answers
// `false` to that flag, so the bare form refused every library global and
// every implicit global:
//
//     delete globalThis.JSON   // true,  typeof JSON === "undefined"
//     delete JSON              // false, typeof JSON === "object"
//
// One object, one property, one [[Delete]] — two answers, chosen by spelling.
// Node v22.22.3 answers `true` to both and makes the bare name a
// ReferenceError afterwards.
//
// The question the standard asks of a global name is the one §9.1.1.4 asks of
// the property: is it configurable? That is `is_configurable_binding`, already
// the single table Phase 431 built, and `define_script_global`/`hoist_var`
// already keep it right for the three kinds. Both spellings now ask it, and
// both remove the binding so the property goes with it.
//
// What must *not* have moved is the other side of the same table: a top-level
// `var` and a function declaration are non-configurable, `undefined`/`NaN`/
// `Infinity` are the three permanent values, and a `let` is not a property at
// all. Each has an assertion below, in the bare spelling that was broken.
//
// Every expected value is Node v22.22.3's, by running the same expression
// there (`vm.runInThisContext`, because a bare `var` in a CommonJS module is
// the module's and not the global object's).
TEST(a_bare_delete_asks_the_same_table_as_the_property_form) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // A reference to `Object`'s prototype kept under a name a delete cannot
    // reach: a successful delete removes the global binding for good, so any
    // assertion written after one that mentions `Object` by name would fail on
    // a ReferenceError of the test's own making rather than on the engine's
    // answer. (`K` itself is a `var`, so it stays.)
    assert(run("var K = Object; 'ok'") == "ok");

    // ---- the bare spelling answers what the property spelling answers -----
    // This is the whole finding. `delete Math` used to be `false` while
    // `delete globalThis.Math` was `true`; the two lines below are the same
    // deletion asked two ways, and the page's `Math` is a library global, so
    // nothing but the spelling differs.
    assert(run("delete Math") == "true");
    assert(run("typeof Math") == "undefined");
    assert(run("K.prototype.hasOwnProperty.call(globalThis, 'Math')") == "false");
    // A bare name that no longer resolves throws, which is the half a test of
    // the boolean alone would miss. Sloppy code, so this is a ReferenceError
    // and not a SyntaxError.
    assert(run("try { Math } catch (e) { e.name }") == "ReferenceError");

    // ---- the same for as many library globals as there are kinds ---------
    // A function (`parseInt`), a constructor (`RangeError`), a namespace
    // object (`JSON`) and a function with a prototype (`Array`): the flag this
    // path used to read was false for all four, and the table says configurable
    // for all four.
    assert(run("delete JSON") == "true");
    assert(run("typeof JSON") == "undefined");
    assert(run("delete parseInt") == "true");
    assert(run("typeof parseInt") == "undefined");
    assert(run("delete RangeError") == "true");
    assert(run("typeof RangeError") == "undefined");
    assert(run("delete Array") == "true");
    assert(run("delete Object") == "true");
    assert(run("[typeof Array, typeof Object, typeof K].join()") == "undefined,undefined,function");

    // ---- a deleted global name can be made again -------------------------
    // `remove_own` took the binding away rather than making it readonly, so
    // the name is free: a sloppy assignment creates it anew and it is an
    // ordinary configurable property, as §9.1.1.4 says of a name a script
    // makes. Node answers `5` here too.
    assert(run("Math = 5; Math") == "5");
    assert(run("K.getOwnPropertyDescriptor(globalThis, 'Math').configurable") == "true");

    // ---- an implicit global goes, and stays gone -------------------------
    // The case this path was reported for: a sloppy assignment makes a
    // configurable property, so a bare `delete` has to take it — and a later
    // bare read is a ReferenceError, not the old value.
    assert(run("implicitForDelete = 1; 'ok'") == "ok");
    assert(run("delete implicitForDelete") == "true");
    assert(run("typeof implicitForDelete") == "undefined");
    assert(run("try { implicitForDelete } catch (e) { e.name }") == "ReferenceError");
    assert(run("K.prototype.hasOwnProperty.call(globalThis, 'implicitForDelete')") == "false");

    // ---- the other side of the table: what must still refuse -------------
    // A top-level `var` and a function declaration are the two things §9.1.1.4
    // makes non-configurable, and they were right before this change; a bare
    // `delete` must not have started sweeping them in.
    assert(run("var declaredForDelete = 1; 'ok'") == "ok");
    assert(run("delete declaredForDelete") == "false");
    assert(run("declaredForDelete") == "1");
    assert(run("function declaredFunction() {} 'ok'") == "ok");
    assert(run("delete declaredFunction") == "false");
    assert(run("typeof declaredFunction") == "function");

    // The three permanent values: not configurable, not deletable, unchanged.
    assert(run("[delete undefined, delete NaN, delete Infinity].join()") == "false,false,false");
    assert(run("[typeof undefined, typeof NaN, typeof Infinity].join()") == "undefined,number,number");

    // A `let` at the top level is not a property of the global object at all,
    // so there is nothing for either spelling to delete.
    assert(run("let lexicalForDelete = 1; 'ok'") == "ok");
    assert(run("delete lexicalForDelete") == "false");
    assert(run("lexicalForDelete") == "1");

    // ---- a declarative binding in a local scope is still not a property --
    // The fix is for the global environment only. A `var` inside a function
    // lives in that function's environment, where `is_deletable` is the right
    // question and the answer is still `false`; a sloppy `eval`'s `var` is the
    // one binding that flag does mark, and it still goes.
    assert(run("(function () { var local = 1; return delete local; })()") == "false");
    assert(run("(function () { eval('var made = 1;'); return delete made; })()") == "true");

    // ---- a `with` object's property is still the object's ----------------
    // The `with`-ancestor loop got the same fix, so it must not have started
    // deleting a global that a `with` body merely can see.
    assert(run("(function () { var o = { p: 1 }; with (o) { return [delete p, 'p' in o].join(); } })()")
           == "true,false");

    // ---- enumerating did not move ----------------------------------------
    assert(run("K.keys(globalThis).indexOf('parseInt')") == "-1");
    assert(run("K.getOwnPropertyNames(globalThis).indexOf('Math') >= 0") == "true");
}
