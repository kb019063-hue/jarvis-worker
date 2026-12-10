# Finding 988 — the inner block installed nothing, the arguments object kept its name, and a default's closure copied

**Severity:** three ordinary sloppy-mode functions answered wrong
against both references. The inner of two blocks declaring one name
never reached the function scope — `(function () { { function f() { return 1; } { function f() { return 2; } } } return f(); })()` returned `1` where
Chromium 158 and Node v22.22.3 return `2`, so any nested block that
re-declares a helper kept the outer definition. A block's `function arguments()` was refused its install, so `typeof arguments` after the
block was `"object"` where both references answer `"function"` — the
arguments object outliving a declaration that replaces it. And a
default parameter's closure saw a snapshot: with `(function (a, b = () => a) { a = 2; return [a, b()]; })(1)` the body read its own `2` and the
closure the argument's `1`, where both references answer `[2,2]` — a
body that assigns a parameter must assign the binding the default's
expression saw.

**Found by:** the landing session on 8 December 2026, on the page that
tried #958 after it merged (row 93 of the table, `docs/tasks/972-three-of-a-functions-scope.md`): 149 of 152 answers were Chromium's
after #958, and these three were wrong before it and after it.

**What changed:** `src/js/JsParser.cpp` stops putting an enclosing
block's function names on the Annex B blocking list (only lexically
declared bindings — `let`/`const`/`class`, catch and `for` heads —
block a nested install, and the inner block's install runs later so it
is the value that stands) and stops appending `arguments` to that list
when an arguments object is needed (a *parameter* of that name still
blocks — it is the binding the replacement `var` would write). Both
programs now install as Chromium and Node install them. `src/js/JsEval.cpp`'s `prepare_function_env` no longer copies the parameter
bindings into the body's variable environment: the body environment
chains to the parameter environment, so an assignment with no `var` of
its own reaches the closure's binding, and a `var a` still shadows it.
Two expectations in `tests/suites/958-vm-refuses-closures-and-block-functions-hoist.cpp`
had recorded the old answers as correct; both now read as the
references do.

**Measured:** the row's three programs off both paths that run them —
`2`, `"function"`, `[2,2]` — pinned by
`tests/suites/988-three-of-a-functions-scope.cpp` with four guards
(parameter-named `arguments` still does not install, `var a` still
shadows, a `let` still blocks, siblings of different names answer
`1:2`). `make test` 930/930; js-conformance 1154/1158 and everyday
90/90; dom-conformance 678/678; WPT 9570/9824 with 0 unlisted; URL
1188/1188; XML 1718/1718; HTML 1973/1973; `verify-bytecode` 950/950
agreeing, 31/31 refused. The paired test262 run loses exactly two
annexB cases — both written in 2017–18, both now answered the other
way by Chromium *and* Node, and named in the phase with the
ecma262-issue they came from — with no other test moved.
