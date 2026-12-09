// A declaration in a single-statement body is refused.
//
// A body that takes one statement — `if`/`else`, `do`, `while`, `for`, a
// label — takes a Statement, and a declaration is not one. So all of these
// are a parse-time SyntaxError, in both modes:
//
//     if (x) async function f() {}      if (x) function* f() {}
//     if (x) class C {}                 if (x) let y = 1;
//     if (x) const y = 1;               do function f() {} while (x)
//     while (x) function f() {}         for (;;) function f() {}
//     for (x in y) function f() {}      for (x of y) function f() {}
//     lbl: async function f() {}        lbl: let y = 1;
//     if (x) lbl: function f() {}       for (;;) lbl: function f() {}
//     if (x) let                        ("let [" is a declaration even
//     [a] = b;                           across the newline)
//
// and a plain `function` in the remaining positions is refused in strict
// mode (`"use strict"; if (x) function f() {}`, `"use strict"; lbl:
// function f() {}`). The exemptions, which keep parsing exactly as before:
// sloppy `if`/`else` plain functions (Annex B.3.4), sloppy label plain
// functions (Annex B.3.5, nested labels too), anything a case clause or a
// block takes (both take a StatementList), `var` bodies, and bodies that are
// expressions (`if (x) async () => {}` is an arrow, not a declaration).
//
// The engine's body parsers all called `parse_declaration_or_statement`, so
// every line in the first group parsed and ran; only `with` had the guard
// (Phase 246). Every expected verdict here is Node v22.22.3's, by running
// the same source there.
//
// The conditions are literals on purpose: a refusal that regressed into an
// acceptance must run clean (or not at all) so the verdict flips, never
// throw a ReferenceError that reads as refused.
TEST(a_declaration_in_a_single_statement_body_is_refused) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // As in Phase 747's suite: `eval_ast` reports a parse error rather than
    // throwing, so the verdict is read from the reported flag.
    const auto refuses = [&](const char* source) {
        page.js.eval(source);
        return page.js.last_eval_failed();
    };
    const auto accepts = [&](const char* source) {
        page.js.eval(source);
        return !page.js.last_eval_failed();
    };

    // ---- the finding: each of these was accepted before ------------------
    // `if`/`else` bodies: every declaration kind, both branches.
    assert(refuses("if (true) async function f() {}"));
    assert(refuses("if (true) function* f() {}"));
    assert(refuses("if (true) async function* f() {}"));
    assert(refuses("if (true) class C {}"));
    assert(refuses("if (true) let y = 1;"));
    assert(refuses("if (true) const y = 1;"));
    assert(refuses("if (true); else async function f() {}"));
    assert(refuses("if (true); else let y = 1;"));
    assert(refuses("if (true); else class C {}"));
    // Loop bodies: a plain function too, even sloppy — Annex B.3.4 is `if`
    // only — and every other kind with it.
    assert(refuses("do function f() {} while (false)"));
    assert(refuses("do async function f() {} while (false)"));
    assert(refuses("do let y = 1; while (false)"));
    assert(refuses("while (false) function f() {}"));
    assert(refuses("while (false) class C {}"));
    assert(refuses("for (var i = 0; false;) function f() {}"));
    assert(refuses("for (var i = 0; false;) async function f() {}"));
    assert(refuses("for (var i = 0; false;) let y = 1;"));
    assert(refuses("for (var k in ({})) function f() {}"));
    assert(refuses("for (var k of ([])) const z = 1;"));
    // Labels: everything but a sloppy plain function.
    assert(refuses("lbl: async function f() {}"));
    assert(refuses("lbl: function* f() {}"));
    assert(refuses("lbl: class C {}"));
    assert(refuses("lbl: let y = 1;"));
    assert(refuses("lbl: const y = 1;"));
    assert(refuses("\"use strict\"; lbl: function f() {}"));
    // A labelled declaration is never a body, sloppy or strict.
    assert(refuses("if (true) lbl: function f() {}"));
    assert(refuses("if (true) lbl: let y = 1;"));
    assert(refuses("for (var i = 0; false;) lbl: function f() {}"));
    assert(refuses("while (false) lbl: async function f() {}"));
    assert(refuses("if (true) a: b: function f() {}"));
    // Strict mode refuses the plain function in the exempt positions too.
    assert(refuses("\"use strict\"; if (true) function f() {}"));
    assert(refuses("\"use strict\"; if (true); else function f() {}"));
    assert(refuses("\"use strict\"; for (var i = 0; false;) function f() {}"));
    // `let [` is a declaration across the newline too, so still no body.
    assert(refuses("if (true) let\n[a] = b;"));
    assert(refuses("do let\n[a] = b; while (false)"));

    // ---- the exemptions: each of these parsed before, and still does -----
    assert(accepts("if (true) function f() {}"));
    assert(accepts("if (true); else function f() {}"));
    assert(accepts("if (true) if (false) function f() {}"));
    assert(accepts("lbl: function f() {}"));
    assert(accepts("{ a: b: function f() {} }"));
    assert(accepts("switch (1) { case 1: function f() {} }"));
    assert(accepts("switch (1) { case 1: async function f() {} }"));
    assert(accepts("\"use strict\"; switch (1) { case 1: function f() {} }"));
    assert(accepts("{ function f() {} }"));
    assert(accepts("{ async function f() {} }"));
    assert(accepts("if (true) var y = 1;"));
    assert(accepts("if (false) lbl: y = 1;"));
    assert(accepts("if (false) lbl: var y = 1;"));
    assert(accepts("if (true) { function f() {} }"));
    assert(accepts("if (true) async () => {};"));
    assert(accepts("for (;;) { let y = 1; break; }"));
    // `with` keeps its own guard from Phase 246; the boundary is unchanged.
    assert(refuses("with ({}) function f() {}"));
    assert(refuses("with ({}) async function f() {}"));

    // ---- `let` is the identifier here, with ASI doing the rest -----------
    // Only `let [` is refused above: any other `let` parses as a statement.
    // `if (false) let` then a newline is the body `let;` and a second
    // statement, so the assignment below runs although the body does not —
    // Node answers 0 for the global, not a ReferenceError for a lexical
    // that was never reached.
    assert(accepts("if (false) let\nx953a = 0;"));
    assert(page.js.eval("x953a").to_string() == "0");
    assert(accepts("for (var i = 0; false;) let\n{}"));
    assert(accepts("if (true) let = 1;"));
    assert(accepts("lbl953: let = 1;"));
    assert(accepts("with ({let: 5}) let\nx953b = 1;"));
    assert(page.js.eval("x953b").to_string() == "1");
    // ... while the same line without the newline has nowhere for the
    // semicolon to go, and strict mode still refuses the identifier itself.
    assert(refuses("\"use strict\"; if (true) let = 1;"));

    (void)js;
}
