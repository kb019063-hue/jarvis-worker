# The harness's evalScript runs a script

**The harness's evalScript runs a script since Phase 1532**
([`docs/phases/1532-the-harnesss-evalscript-runs-a-script.md`](../phases/1532-the-harnesss-evalscript-runs-a-script.md),
[finding](../findings/1532-the-runners-evalscript-was-an-indirect-eval.md)):
the test262 runner answered `$262.evalScript` with `(0, eval)` — Phase 1254's
comment believed indirect eval was what the harness contract asks for, and
the contract says "run source as a script". Eight `language/global-code`
tests measured the difference (a script's vars are non-configurable
properties, its lexical declarations collide with a previous script's, and a
refused script creates nothing) and failed on the substitution, not on the
engine. The shell now installs `__litebird_run_script__` (script semantics,
errors propagate to the caller), the runner calls it, and the script door
learned the one check it was missing — a second script's lexical declaration
refuses the first script's (§16.1.7 step 3) — which retired the engine's
REPL-like relaxation and scoped the suites that leaned on it. The two
non-extensible creation refusals are worded as Node words them
(`Cannot add property …`). `language/global-code` and
`annexB/language/global-code` are both 100% (42/42, 171/171) — **25 test262
tests gained, 0 lost**, the graded default directories unmoved at 15,639.

**Still open:** the `$262` members the engine cannot answer — `createRealm`
(a second realm; the seven `this-cross-realm-*` files of Annex B's `RegExp`
statics and the two `arguments-realm` files of `built-ins/Proxy` ask for it),
`agent` (`Atomics` and a second agent), `IsHTMLDDA`, and a
`SharedArrayBuffer` to refuse.

## Files

`tools/conformance/run_test262.py`, `src/js/JsInterpreter.cpp`
(`init_builtins`'s native, `install_global_object_hooks` untouched),
`src/js/JsEval.cpp` (the script-side lexical check, the two wordings),
`tests/suites/1532-the-harness-s-evalscript-runs-a-script.cpp`

## Described in

ECMA-262 §16.1.7 (GlobalDeclarationInstantiation), §19.2.1.2
(EvalDeclarationInstantiation), §9.1.1.4 (the global environment's two
records); test262's harness contract for `$262.evalScript`;
`language/global-code/*`, `annexB/language/global-code/*`

## Note

Node v22.22.3 with `vm.runInThisContext` as `evalScript` is the oracle for
the script door, and `(0, eval)` for the eval door — measured with each
before believing either. The graded `script-decl-func-err-non-configurable`
pair is the one fork where the standard and Node part: test262 asks for the
spec's TypeError and the engine gives it, so the tests pass here and fail on
Node's harness. Do not "fix" the engine to match Node there.
