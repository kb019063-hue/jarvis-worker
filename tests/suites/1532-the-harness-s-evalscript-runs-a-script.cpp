// Phase 1532, finding 1532: what the harness's evalScript runs is a script.
//
// The test262 runner used to answer `$262.evalScript` with an indirect eval,
// where a `var` is a configurable, deletable global and no lexical
// declaration ever collides with a previous script's. The harness contract
// says "run source as a script": a script's vars are non-configurable
// properties (§9.1.1.4), its lexical declarations collide with the ones a
// previous script made (§16.1.7 step 3), and nothing of a refused script is
// created. The shell's `__litebird_run_script__` is that run — the same run
// `--run-js` gives a test — and its errors propagate to the caller, so a
// script can catch what its second script refused, the way test262's
// `assert.throws` does. Node v22.22.3 (vm.runInThisContext) answers every
// case here as the engine does.

TEST(the_harness_s_evalscript_runs_a_script) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto run = [&](const std::string& source) { js.eval(source); return js.last_eval_failed(); };
    auto ask = [&](const std::string& source) { return js.eval(source).to_string(); };

    // A script's `var` is the non-configurable property §9.1.1.4 makes it.
    assert(run("var brandNew;") == false);
    assert(ask("JSON.stringify(Object.getOwnPropertyDescriptor(globalThis, 'brandNew'))") ==
           "{\"writable\":true,\"enumerable\":true,\"configurable\":false}");

    // An eval's `var` stays configurable and deletable (§19.2.1.2 step 5.a,
    // CreateGlobalVarBinding with D = true).
    assert(run("(0, eval)('var evalVar = 1;')") == false);
    assert(ask("JSON.stringify(Object.getOwnPropertyDescriptor(globalThis, 'evalVar'))") ==
           "{\"value\":1,\"writable\":true,\"enumerable\":true,\"configurable\":true}");
    assert(ask("String(delete globalThis.evalVar) + '|' + typeof globalThis.evalVar") == "true|undefined");

    // A second script's lexical declaration refuses the first script's, with
    // the already-declared sentence, for `let`, `const` and `class` alike.
    assert(run("let lexOnce = 1;") == false);
    assert(ask("try { __litebird_run_script__('let lexOnce = 2;'); 'none' } catch (e) { e.name + '|' + e.message }") ==
           "SyntaxError|Identifier 'lexOnce' has already been declared");
    assert(ask("try { __litebird_run_script__('const lexOnce = 3;'); 'none' } catch (e) { e.name }") == "SyntaxError");
    assert(ask("try { __litebird_run_script__('class lexOnce {}'); 'none' } catch (e) { e.name }") == "SyntaxError");
    assert(ask("String(lexOnce)") == "1");

    // The refusal is a function declaration's too (§16.1.7 step 5.a, the
    // HasLexicalDeclaration question of GlobalDeclarationInstantiation), and
    // a script that holds one creates nothing: the `var` beside the refused
    // lexical never reaches the global object.
    assert(ask("try { __litebird_run_script__('var beside; let lexOnce;'); 'none' } catch (e) { e.name }") == "SyntaxError");
    assert(ask("String(typeof beside)") == "undefined");

    // An eval's var colliding with a global lexical is refused the same way —
    // Node v22.22.3 answers SyntaxError for `(0, eval)('var lexOnce;')`.
    assert(ask("try { __litebird_run_script__('(0, eval)(\"var lexOnce;\")'); 'none' } catch (e) { e.name }") == "SyntaxError");
    assert(ask("String(lexOnce)") == "1");

    // What is not refused: a script's `let` over an eval's `var` — an eval
    // var is a configurable property, not a var-declaration of the global
    // environment, so §16.1.7 step 3 has no HasVarDeclaration answer for it.
    assert(run("(0, eval)('var crossVar;')") == false);
    assert(run("let crossVar;") == false);
    assert(ask("String(typeof crossVar)") == "undefined");

    // A function declaration over an existing non-configurable property is
    // the spec's TypeError (CreateGlobalFunctionBinding steps 6 and 7) —
    // test262's script-decl-func-err-non-configurable pins the type.
    assert(run("Object.defineProperty(globalThis, 'ncProp', { configurable: false, value: 0, writable: false, enumerable: false });") == false);
    assert(ask("try { __litebird_run_script__('function ncProp() {}'); 'none' } catch (e) { e.name }") == "TypeError");

    // A fresh binding on a non-extensible global is refused with the wording
    // Node gives a creation: `Cannot add property`, not the
    // Object.defineProperty sentence.
    assert(run("Object.preventExtensions(globalThis);") == false);
    assert(ask("try { __litebird_run_script__('var freshVar;'); 'none' } catch (e) { e.name + '|' + e.message }") ==
           "TypeError|Cannot add property freshVar, object is not extensible");
}
