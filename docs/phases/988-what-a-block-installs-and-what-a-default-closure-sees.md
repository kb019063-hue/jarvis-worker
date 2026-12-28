# Phase 988 — what a block installs, and what a default's closure sees

**Finding:** [`docs/findings/988-the-inner-block-installed-nothing-the-arguments-object-kept-its-name-and-a-default-closure-copied.md`](../findings/988-the-inner-block-installed-nothing-the-arguments-object-kept-its-name-and-a-default-closure-copied.md)

**Task:** [972 — Three of a function's scope](../tasks/972-three-of-a-functions-scope.md) (row 93)

**Suite:** `tests/suites/988-three-of-a-functions-scope.cpp`

**Pull request:** `#988`

**Date:** 2026-12-09

## What changed

Three programs, three causes, all measured against Chromium 158 on
8 December 2026 and still wrong on `main` after #958:

1. **An enclosing block's function declaration does not block a nested
   one** (`src/js/JsParser.cpp`, `collect_annex_b_stmt`). The Annex B
   eligibility pass pushed every block's function names onto the
   blocking list before recursing, so the inner of two blocks of one
   name was never marked `annex_b_hoist` and installed nothing: the
   function scope kept the outer's `1` where Chromium and Node keep the
   inner's `2`. Replacing the inner declaration with `var F` conflicts
   with no lexical — the blocking list keeps `let`/`const`/`class`,
   catch and `for` heads, which is what the early errors name — and the
   inner block's install runs later, so it is the value that stands.
2. **A block function named `arguments` installs when no parameter has
   that name** (`src/js/JsParser.cpp`, `collect_annex_b_for_function`).
   The pass appended `arguments` to the blocking list whenever an
   arguments object was needed, citing §10.2.11 step 22.f; with that
   block in place the object kept its name and `typeof arguments` after
   the block was `"object"` where Chromium and Node answer `"function"`.
   Only a *parameter* named `arguments` still blocks — the binding the
   replacement `var` would write — which is the one case both
   references also keep.
3. **The body's variable environment chains to the parameters instead
   of copying them** (`src/js/JsEval.cpp`, `prepare_function_env`).
   With defaults, the body's environment was built by copying every
   parameter binding's value across: a default's closure captured the
   parameter environment, the body assigned its own copy, and
   `(function (a, b = () => a) { a = 2; return [a, b()]; })(1)` answered
   `[2,1]` where both references answer `[2,2]`. The copy is gone —
   the body environment's parent *is* the parameter environment — so
   with no `var a` of its own the body assigns the binding the closure
   saw, and with `var a` the fresh binding shadows it, which is the
   guard the suite pins (`[2,1]`).

Two expectations in #958's suite had recorded the old answers as
correct (`"1"` for the nested blocks, `"[object Arguments]"` for the
`arguments` block); both are now what Chromium and Node answer, with
the change noted beside them.

## Measured

`tests/suites/988-three-of-a-functions-scope.cpp` pins the row's three
programs — the first through both paths (interpreter and bytecode),
the other two through the interpreter with the bytecode path's refusal
named (`typeof arguments` makes the function one the VM declines;
the default's closure is a closure) — plus four guards: the
parameter-named-`arguments` block stays uninstalled, `var a` still
shadows, a `let f` of an enclosing block still blocks, and sibling
blocks of different names were never at issue.

Verification: `make test` 930/930; `make js-conformance` 1154/1158 with
the everyday probe 90/90; `make dom-conformance` 678/678; `make wpt`
9570/9824 with 0 unlisted; `make url-conformance` 1188/1188; `make
xml-conformance` 1718/1718; HTML tree construction 1973/1973; `make
verify-bytecode` 950/950 agreeing and 31/31 still refused.

**test262, and the two cases it keeps against this change.** The paired
run over `annexB` and eighteen `language/` directories
(`run_test262.py`, the pinned `2e58f87`) goes 4606 → 4604 of 4843: two
lost, none gained, none otherwise moved — `block-decl-func-skip-arguments.js`
and `block-decl-nested-blocks-with-fun-decl.js`, both written in 2017–18
to the spec text of the day, both now answered the other way by
Chromium 158 *and* Node v22.22.3, which is what this engine now does.
The first tests ecma262 #815's reading of §10.2.11 step 22.f (the
restore-everything patch, #889, was left unmerged there); the second
reads the inner nested block's replacement as an early error against
the outer block's function. The row's references disagree with both,
and the row is the task: the two losses are recorded here rather than
worked around, and no other test of the suite moved.
