// An async or generator function redeclared in a sloppy block is refused.
//
// In a sloppy block two plain functions of one name are one `var` binding
// and the later wins (Annex B.3.2) — but an async function, a generator,
// and an async generator are lexical names there whatever the mode
// (§14.2.1), so any pair with one of them in it is a duplicate-lexical
// SyntaxError. All of these throw, in a block and across the cases of a
// `switch`:
//
//     { async function f() {} function f() {} }
//     { function f() {} async function f() {} }
//     { function* f() {} function* f() {} }
//     { async function* f() {} async function f() {} }
//     { async function f() {} async function f() {} }
//     { function f() {} function* f() {} }
//     switch (0) { case 1: async function f() {} default: function f() {} }
//     switch (0) { case 1: function* f() {} default: function f() {} }
//
// and these parse, as before:
//
//     { function f() {} function f() {} }              (later wins)
//     switch (0) { case 1: function f() {} default: function f() {} }
//     function g() { async function f() {} async function f() {} }
//     function g() { async function f() {} function f() {} }
//
// A function body takes every pair because all four kinds are `var` names
// there; strict blocks refused plain pairs already (Phase 747) and still
// do. Phase 747's checker exempted function pairs whatever their kind —
// `is_block_function` counted names, never kinds — so every line in the
// first group parsed and ran.
//
// Every expected verdict here is Node v22.22.3's, by running the same
// source there — a fresh `new Function(source)` for each.
TEST(an_async_or_generator_function_redeclared_in_a_sloppy_block_is_refused) {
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
    // Blocks: every kind-pair with an async or generator in it, both
    // orders where the kinds differ.
    assert(refuses("{ async function f968() {} function f968() {} }"));
    assert(refuses("{ function f968() {} async function f968() {} }"));
    assert(refuses("{ function* f968() {} function* f968() {} }"));
    assert(refuses("{ async function* f968() {} async function f968() {} }"));
    assert(refuses("{ async function f968() {} async function f968() {} }"));
    assert(refuses("{ function f968() {} function* f968() {} }"));
    assert(refuses("{ async function* f968() {} function* f968() {} }"));
    assert(refuses("{ function* f968() {} async function* f968() {} }"));
    // Switches: the same pairs across cases.
    assert(refuses("switch (0) { case 1: async function f968() {} default: function f968() {} }"));
    assert(refuses("switch (0) { case 1: function f968() {} default: async function f968() {} }"));
    assert(refuses("switch (0) { case 1: function* f968() {} default: function* f968() {} }"));
    assert(refuses("switch (0) { case 1: async function* f968() {} default: function f968() {} }"));
    // Strict blocks refused plain pairs already; the kind-pairs throw there
    // too, as they always did.
    assert(refuses("\"use strict\"; { async function f968() {} function f968() {} }"));
    assert(refuses("\"use strict\"; { function f968() {} function f968() {} }"));

    // ---- the exemptions: each of these parsed before, and still does -----
    // Sloppy plain pairs: one `var` binding, the later wins.
    assert(accepts("{ function f968() {} function f968() {} }"));
    assert(accepts("switch (0) { case 1: function f968() {} default: function f968() {} }"));
    // Function bodies: all four kinds are `var` names there.
    assert(accepts("function g968() { async function f968() {} async function f968() {} }"));
    assert(accepts("function g968() { async function f968() {} function f968() {} }"));
    assert(accepts("function g968() { function* f968() {} function* f968() {} }"));
    assert(accepts("function g968() { function f968() {} function f968() {} }"));

    (void)js;
}
