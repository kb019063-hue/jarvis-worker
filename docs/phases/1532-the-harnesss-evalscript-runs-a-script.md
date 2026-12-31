# Phase 1532: The harness's evalScript runs a script

Task 1532, [finding 1532](../findings/1532-the-runners-evalscript-was-an-indirect-eval.md).
The test262 runner has answered `$262.evalScript` with an indirect eval since
Phase 1254 gave the runner its `$262` — the comment there said *"which indirect
`eval` does — that is what the harness contract asks for"*, and the contract
says the opposite.

## What was wrong

The `$262` contract (test262's harness section) says of `evalScript(source)`:
"Run source as a script. Return the script's completion value." An indirect
`eval` is not that. ECMA-262 splits the two doors:

- A **script** (§16.1.7 GlobalDeclarationInstantiation) makes its `var` and
  function declarations non-configurable properties of the global object
  (§9.1.1.4), leaves an existing own property of the same name untouched
  whether the object is extensible or not, and refuses a lexical declaration
  that collides with a `var`, a function, a lexical binding a *previous*
  script made, or a restricted global — before anything of the script is
  created (step 3 precedes step 5).
- A **direct or indirect `eval`** (§19.2.1.2 EvalDeclarationInstantiation)
  makes its `var` bindings configurable and deletable object properties
  (CreateGlobalVarBinding with D = true) confined to the call.

Eight tests of `language/global-code` measured the split through the harness
and failed: `script-decl-var` and `script-decl-func` read the descriptor of a
var a script declared (`configurable: false` where an eval gives `true`),
`script-decl-lex-lex`, `script-decl-lex` and `script-decl-lex-var` refuse a
second script's `let` against the first script's (an eval refuses nothing of
the kind), `script-decl-lex-restricted-global` refuses `let undefined`, and
`script-decl-lex-var-declared-via-eval` and `script-decl-lex-deletion` sort
the two doors out. Node v22.22.3 with its own harness
(`vm.runInThisContext`) passes all of them, and fails all eight when its
`evalScript` is swapped for `(0, eval)` — the runner's substitution was the
defect, measured on both engines with each harness.

## What changed

- `src/js/JsInterpreter.cpp` installs `__litebird_run_script__` beside the
  shell's `gc`: a native that parses and runs its argument the way `--run-js`
  runs a test (script semantics), answers the completion value, and lets a
  syntax error or a throw propagate to the caller so `assert.throws` can see
  it. It sits in the global environment like `gc` — non-enumerable (the
  bindings `init_builtins` defines are marked builtin), resolved by name.
- `tools/conformance/run_test262.py` calls it from `$262.evalScript` and the
  comment that said indirect eval was the contract now says why it is not.
- The script door learned the one check it was missing:
  `run_program`'s script-side GlobalDeclarationInstantiation refused a lexical
  declaration against a non-configurable global property but not against a
  lexical binding a previous script made; now it refuses both (§16.1.7 step 3,
  HasLexicalDeclaration), before the script creates anything. The engine's own
  comment said the check was left out *"because existing `TestPage` unit
  suites reuse names like `class C {}` across calls"* — those suites now scope
  their scripts, with a comment each, the way Phase 747's moved suites did.
- The two refusals a *fresh* binding on a non-extensible global makes are
  worded the way Node v22.22.3 words a creation — `Cannot add property N,
  object is not extensible` — where the engine carried the
  `Object.defineProperty` sentence. The graded refusals of
  `script-decl-func-err-non-configurable` and `…-non-extensible` are
  TypeErrors on both engines and stay untouched.

## Verification

```
$ python3 tools/conformance/run_test262.py --binary now=build/litebird language/global-code annexB/language/global-code
language/global-code      42 tests run … now 42 pass (100.0%)      # was 34
annexB/language/global-code 171 tests run … now 171 pass (100.0%)  # was 154
```

The A/B against the tree without the change
(`--binary before=/tmp/lb-before-1532 --binary now=build/litebird`) gains
**25 tests — 8 in `language/global-code`, 17 in
`annexB/language/global-code` — and loses none**, and the graded default
directories (`built-ins/Object` … `language/expressions/property-accessors`,
15,686 tests) are 15,639 on both binaries: nothing outside the two touched
directories moved. `make test` passes with the suites that reused lexical
names across calls scoped (`tests/suites/507-…`, `tests/suites/747-…`,
`tests/suites/526-…`, `tests/suites/278-…`, and ten `tests/test_suite.cpp`
tests), and `tests/suites/1532-the-harness-s-evalscript-runs-a-script.cpp`
pins the script/eval split: the descriptors of both doors, the refusal
sentences, the nothing-created ordering, and the `Cannot add property`
wording.

## Still open

The `$262` members the engine cannot answer stay unprovided:
`createRealm` (a second realm — the seven `this-cross-realm-*` files of
Annex B's `RegExp` statics and the two `arguments-realm` files of
`built-ins/Proxy` ask for it), `agent` (`Atomics`), `IsHTMLDDA`, and a
`SharedArrayBuffer` to refuse. Each is a task of its own shape.
