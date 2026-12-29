// A duplicate lexical declaration is a SyntaxError the parser never made.
//
// §14.2.1 gives a `StatementList` two early errors: its
// `LexicallyDeclaredNames` may not contain duplicates, and its
// `VarDeclaredNames` may not contain any of them. §14.1.2 says the same for a
// function body and §16.1.1 for a script. So all of these are SyntaxErrors:
//
//     { let a; let a; }                 { class A {} class A {} }
//     { let a; var a; }                 { var a; let a; }
//     { let a; { var a; } }             switch (1) { case 1: let s;
//                                         case 2: let s; }
//     let a; let a;                     let a; function a() {}
//     function f() { let a; let a; }    function f() { let a; var a; }
//     try {} catch (e) { let e; }       for (const x of []) { var x; }
//
// and these are not:
//
//     { var a; { let a; } }             let y; { let y; }
//     { var j; var j; }                 function f(a) { var a; }
//     try {} catch (e) { var e; }       function f() {} function f() {}
//     let i; function f() { var i; }
//
// The engine's parser already recorded every block's `lexical_decls` and
// `functions`, but nothing ever asked whether they repeated, so every line in
// the first group was accepted and ran. `run_test262.py` showed exactly four
// failing early-error tests — two `static-init-invalid-lex-*` and two
// `class-definition-evaluation-*-duplicate-binding` — which is this gap.
//
// The case that decides the shape of the fix is what a **function declaration**
// is. In a block it is a lexical name (§14.2.1's Annex B note), so
// `{ function f(){} var f; }` is an error and `{ function f(){} let f; }` is
// too. In a function body or a script it is a `var` (Annex B), so
// `function g() { function f(){} var f; }` and `function f(){} function f(){}`
// are both legal, while `function g() { let f; function f(){} }` is an error.
//
// Every expected verdict here is Node v22.22.3's, by running the same
// statement there — a fresh `new Function(source)` for each, which is a parse
// of exactly that source.
TEST(a_duplicate_lexical_declaration_is_a_syntax_error) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // A statement is a SyntaxError if it fails to parse at all. `eval_ast`
    // reports a parse error rather than throwing, so the verdict is read from
    // the reported flag: `m_last_eval_failed` is what a `<script>` with a
    // syntax error leaves behind.
    const auto refuses = [&](const char* source) {
        page.js.eval(source);
        return page.js.last_eval_failed();
    };

    // ---- the finding: each of these was accepted before ------------------
    // §14.2.1's first early error, duplicate lexical names in one block.
    assert(refuses("{ let a; let a; }"));
    assert(refuses("{ const a = 1; const a = 2; }"));
    assert(refuses("{ class A {} class A {} }"));
    assert(refuses("{ let a; class a {} }"));
    assert(refuses("{ let a, a; }"));
    // ... and the second, a `var` against a lexical name, in both orders.
    assert(refuses("{ let a; var a; }"));
    assert(refuses("{ var a; let a; }"));
    assert(refuses("{ let a; function a(){} }"));
    assert(refuses("{ function f(){} var f; }"));
    assert(refuses("{ var f; function f(){} }"));
    // A `var` in a *nested* block is still this block's `VarDeclaredNames`.
    assert(refuses("{ let a; { var a; } }"));
    assert(refuses("{ let a; { { { var a; } } } }"));
    // A script's own scope.
    assert(refuses("{ let a; let a; }"));
    assert(refuses("{ let a; var a; }"));
    assert(refuses("{ let a; function a(){} }"));
    assert(refuses("{ function g(){} let g; }"));
    // A function body, and a lexically bound parameter name.
    assert(refuses("{ function f(){ let a; let a; } }"));
    assert(refuses("{ function f(){ var a; let a; } }"));
    assert(refuses("{ function f(){ let e; function e(){} } }"));
    assert(refuses("{ function f(){ function e(){} let e; } }"));
    assert(refuses("{ function f(a){ let a; } }"));
    assert(refuses("{ function f(a){ class a {} } }"));
    assert(refuses("{ function f(a){ let b; var b; } }"));
    // Every case shares the switch body's one scope (§14.12).
    assert(refuses("switch(1){ case 1: let s; break; case 2: let s; break; }"));
    assert(refuses("switch(1){ case 1: let s; break; case 2: var s; break; }"));
    assert(refuses("switch(1){ case 1: const s = 1; break; case 2: function s(){} }"));
    // A catch parameter shares its body's scope, but destructuring is not
    // Annex B's exemption (only a simple identifier is).
    assert(refuses("try{}catch(e){ let e; }"));
    assert(refuses("try{}catch(e){ const e = 1; }"));
    assert(refuses("try{}catch([a]){ var a; }"));
    assert(refuses("try{}catch([a]){ let a; }"));
    assert(refuses("try{}catch({a}){ var a; }"));
    // A `for` head's lexical name wraps the body (§14.7.5).
    assert(refuses("{ for (const x of []) { var x; } }"));
    assert(refuses("{ for (let y of []) { var y; } }"));
    assert(refuses("{ for (let z in {}) { var z; } }"));
    assert(refuses("{ for (const w of []) { { var w; } } }"));
    // A duplicate inside one declaration.
    assert(refuses("{ for (let q, q;;) { break; } }"));
    assert(refuses("{ const [x, x] = [1, 2]; }"));

    // ---- and these stay legal -------------------------------------------
    // A `var` outside and a `let` inside are different scopes.
    assert(!refuses("{ var a; { let a; } }"));
    assert(!refuses("{ let z; } { let z; }"));
    assert(!refuses("{ let y; { let y; } }"));
    assert(!refuses("{ let y; function f(){ let y; } }"));
    // A `var` may repeat freely.
    assert(!refuses("{ var j; var j; }"));
    assert(!refuses("{ var j; var j; }"));
    assert(!refuses("{ class C { static { var s; var s; } } }"));
    // A parameter is a `var` binding for this check.
    assert(!refuses("{ function f(a){ var a; } }"));
    assert(!refuses("{ function f(a, b){ var a; var b; } }"));
    // Annex B: a simple identifier catch parameter is not a lexical clash.
    assert(!refuses("try{}catch(e){ var e; }"));
    // Annex B: two function declarations of one name in sloppy code are one
    // binding, at a script's top level and in a function body.
    assert(!refuses("{ function f(){} function f(){} }"));
    assert(!refuses("{ function g(){ function f(){} var f; } }"));
    assert(!refuses("{ function f(){} function f(){} }"));
    // A `var` never escapes the function that declares it.
    assert(!refuses("{ let i; function f(){ var i; } }"));
    assert(!refuses("{ let i; function f(){ for (var i = 0; false;) {} } }"));
    assert(!refuses("{ let a; function g(){ var a; } }"));
    // A lexical head and a `var` head are different things.
    assert(!refuses("{ for (var w of []) { var w; } }"));
    assert(!refuses("{ class D { m(){ let x; let y; } } }"));

    // ---- strict code: two block function declarations are two names ------
    // §14.2.1's Annex B note is for sloppy code alone; strict code has no
    // duplicate-function exemption.
    assert(refuses("\"use strict\"; { function f(){} function f(){} }"));
    // ... while the sloppy forms above stay legal, and a function **body** is
    // unaffected either way: its function declarations are `var` names, so two
    // of one name are one binding in strict code too.
    assert(!refuses("{ function f(){} function f(){} }"));
    assert(!refuses("{ function f(){ function g(){} function g(){} } }"));
    assert(!refuses("\"use strict\"; function f(){ function g(){} function g(){} }"));

    // ---- a syntax error does not run, even in part -----------------------
    // §16.1.1: the whole script is refused before its first statement runs.
    assert(page.js.eval("{ var ran = 'no'; { let q; let q; } }").to_string() == "undefined");
    assert(js.eval("typeof ran").to_string() == "undefined");
}
