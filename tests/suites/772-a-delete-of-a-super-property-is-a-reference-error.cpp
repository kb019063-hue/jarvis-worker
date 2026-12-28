// A `delete` of a super property is a ReferenceError.
//
// §13.5.1.1 (UnaryExpression : delete UnaryExpression) reads
//
//     1. Let exprRef be ? Evaluation of UnaryExpression.
//     2. If exprRef is a SuperReference, throw a ReferenceError exception.
//     3. Let ref be ? Evaluation of UnaryExpression.   (as a reference)
//     ...
//
// Step 2 is unusual in two ways. A super property is not a property with a
// [[Delete]] that can answer false — it is a reference kind the language
// refuses to delete at all, and it throws in **sloppy** code too, where every
// other `delete` is an answer rather than a throw. And the throw comes before
// converting the computed key to a property key or checking the base; the
// computed-key expression itself is evaluated first (Phase 815).
//
// The engine had no case for it. Because `delete` of a Member read the object
// and then called `delete_property`, `delete super.x` fell through to the
// ordinary path, and every one of those differences showed:
//
//     class A { m(){ delete super.x; } }  new A().m()
//                                 Node ReferenceError,  engine ran, `true`
//     class B extends null { m(){ delete super.x; } }
//                                 Node ReferenceError,  engine TypeError
//     class C { m(){ delete super[k] } }  // k a throwing Proxy-less toString
//                                 Node ReferenceError,  engine Test262Error
//
// — the third is the one that says the order is wrong and not only the
// exception kind: the engine evaluated the key, so a program could observe it.
//
// What must NOT change: every other `delete` keeps its answer (`delete o.a` is
// true, `delete o` is false, a non-configurable property throws TypeError in
// strict code), and `super.x` still reads, writes and calls normally.
//
// Every expected value is Node v22.22.3's, by running the same function there.
TEST(a_delete_of_a_super_property_is_a_reference_error) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the finding: a super property throws, in a class method ----------
    assert(run("(function(){ class A { m(){ delete super.x; } }"
               "try { new A().m(); return 'ran'; } catch (e) { return e.name; } })()")
           == "ReferenceError");
    // ... and yields nothing, so `return delete super.x` never returns `true`.
    assert(run("(function(){ class A { m(){ return delete super.x; } }"
               "try { return String(new A().m()); } catch (e) { return e.name; } })()")
           == "ReferenceError");
    // A static method is the same reference kind.
    assert(run("(function(){ class A { static m(){ return delete super.x; } }"
               "try { return String(A.m()); } catch (e) { return e.name; } })()")
           == "ReferenceError");
    // An object literal's method too — `super` there is `Object.prototype`.
    assert(run("(function(){ var o = { m(){ return delete super.x; } };"
               "try { return String(o.m()); } catch (e) { return e.name; } })()")
           == "ReferenceError");
    // Sloppy code is not exempt: every other delete answers, this one throws.
    assert(run("(function(){ class A { m(){ return delete super.x; } }"
               "var r; try { r = String(new A().m()); } catch (e) { r = e.name; } return r; })()")
           == "ReferenceError");

    // ---- key expression runs, conversion and base check do not ------------
    // A computed key is not converted, so its `toString` never runs.
    assert(run("(function(){"
               "  class A { m(){ var k = { toString: function(){ throw new Error('ToPropertyKey ran'); } };"
               "                   return delete super[k]; } }"
               "  try { new A().m(); return 'ran'; } catch (e) { return e.name; } })()")
           == "ReferenceError");
    // The computed key expression is evaluated; its abrupt completion wins.
    assert(run("(function(){ class A { m(){ return delete super[null.boom]; } }"
               "try { new A().m(); return 'ran'; } catch (e) { return e.name; } })()")
           == "TypeError");
    // A `super` whose base is null would be a TypeError on the ordinary path;
    // the ReferenceError comes first, which is what test262's
    // `super-property-null-base.js` asserts.
    assert(run("(function(){ class B extends null { m(){ return delete super.x; } }"
               "try { Object.create(B.prototype).m(); return 'ran'; } catch (e) { return e.name; } })()")
           == "ReferenceError");

    // ---- what must not change --------------------------------------------
    // An ordinary property delete, and the two answers it has.
    assert(run("(function(){ var o = { a: 1 }; return String(delete o.a); })()") == "true");
    assert(run("(function(){ var o = { a: 1 }; delete o.a; return String('a' in o); })()") == "false");
    assert(run("(function(){ var o = {}; return String(delete o.missing); })()") == "true");
    // A binding is not a property (§13.5.1.1 step 4): false in sloppy code.
    assert(run("(function(o){ return String(delete o); })()") == "false");
    // A non-configurable property: strict code makes it a TypeError.
    assert(run("(function(){ 'use strict'; var o = {};"
               "Object.defineProperty(o, 'k', { value: 1 });"
               "try { return String(delete o.k); } catch (e) { return e.name; } })()")
           == "TypeError");
    // And an optional chain is still an ordinary delete.
    assert(run("(function(){ var o = { a: 1 }; return String(delete o?.a); })()") == "true");

    // ---- `super` in its three working forms is untouched -----------------
    assert(run("(function(){ class A { f(){ return 'A'; } }"
               "class B extends A { f(){ return super.f() + 'B'; } } return new B().f(); })()")
           == "AB");
    assert(run("(function(){ class A { get x(){ return 7; } }"
               "class B extends A { m(){ return super.x; } } return String(new B().m()); })()")
           == "7");
    assert(run("(function(){ class A { set x(v){ this._v = v; } }"
               "class B extends A { m(){ super.x = 5; return this._v; } }"
               "return String(new B().m()); })()")
           == "5");
}
