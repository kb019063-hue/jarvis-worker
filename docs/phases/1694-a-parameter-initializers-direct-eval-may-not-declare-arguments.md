# A parameter initializer's direct eval may not declare `arguments`

**Phase 1694** refuses, in `EvalDeclarationInstantiation`, the one
declaration shape its intervening-environment walk cannot see: a
sloppy direct eval evaluated in an ordinary function's parameter
environment declaring `arguments` by `var` or by function declaration.
§19.2.1.4 puts the refusal there because the parameter environment is
the environment carrying the function's `arguments` object binding
while the initializers run. The walk asked every environment strictly
between the eval's lexical environment and its variable environment
for the name — which catches a parameter itself named `arguments` —
but an ordinary parameter environment holds no such binding in this
engine's model (the `arguments` object, when the body uses one, is
bound in the enclosing function environment), so
`function f(p = eval("var arguments")) {}` ran and declared the name.
Pinned test262's 88 generated `declare-arguments` failures are exactly
this shape across plain, generator, async generator and method
functions, with every body variant and with no pre-existing binding.
Chromium 158 probed differentially before the fix and after:
ordinary functions, methods and class constructors throw;
arrows declare in their own environment and keep doing so; body
evals, `let arguments` in the eval text, indirect eval and strict
eval text (already a SyntaxError at parse here, as in Chromium) are
unchanged. The suite is
[`tests/suites/1694-a-parameter-initializers-direct-eval-may-not-declare-arguments.cpp`](../../tests/suites/1694-a-parameter-initializers-direct-eval-may-not-declare-arguments.cpp).

## What changed

In `src/js/JsEval.cpp`: `prepare_function_env` marks the parameter
environment it creates for an ordinary (non-arrow) function, and
`run_program` refuses a sloppy direct eval's `var`/`function`
declaration of `arguments` from a marked environment before any
hoisting mutates anything, with the same SyntaxError sentence the
intervening walk uses. In `include/litebird/js/JsInterpreter.hpp`:
the `m_is_parameter_scope` flag on `JsEnvironment`, set by
`mark_parameter_scope()` and cleared on every reuse path — a pooled
environment must not carry the mark into an unrelated call. Arrows'
parameter environments stay unmarked, which is the whole of the
arrow exemption.

## Verification

- Pinned test262 (2e58f87d8350): `language/eval-code` 341/343 with
  both remaining failures the `cptn-nrml-empty-for` completion-value
  defect (direct and indirect), untouched and not this phase's; the
  88 `declare-arguments` cases all pass (were 88 of the 89
  direct-eval failures). Full `language` scan 22,292 → 22,380 pass
  with zero regressions against the pre-fix scan; the graded set is
  unchanged at 15,669/15,686 (this directory is outside it), its 17
  known failures all claimed or Chromium-matching elsewhere.
- Chromium 158 differential probes (five scripts, ~40 shapes):
  parameter-initializer evals for plain/generator/async-generator
  functions, methods, class constructors and methods, named function
  expressions; arrows top-level and nested; nested functions called
  from an initializer; body, block, catch and nested-function evals;
  strict eval text and strict callers; indirect eval — identical
  answers after the fix, including generators throwing on the call.
- Suites 1694 passes alone; `make test` stops at the sandbox's
  rotating worker-startup timing assertion
  (`worker_event_target_error_and_message_dispatch`), which passes
  alone on this tree and is left for CI as in Phases 1620/1647/1666.
  js-conformance steady at 1202/1203.
