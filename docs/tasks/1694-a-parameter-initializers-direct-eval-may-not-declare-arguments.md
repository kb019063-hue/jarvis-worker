# A parameter initializer's direct eval may not declare `arguments`

**A sloppy direct eval that runs in an ordinary function's parameter
initializer may not declare `arguments` — neither `var arguments` nor
`function arguments` — and the call throws a SyntaxError.**
`EvalDeclarationInstantiation` (§19.2.1.4) refuses it because the
parameter environment is the environment that carries the function's
`arguments` object binding while the initializers run: declaring the
name there would collide with that binding. Litebird's instantiation
only refuses a `var`/`function` that would cross an intervening
environment already holding the name, which covers a parameter itself
named `arguments` but not the ordinary parameter environment — so
`function f(p = eval("var arguments")) {}` runs here where Chromium
158 throws, whatever the body holds (`var`, `let` or a function
declaration named `arguments`, or nothing at all). Measured on the
pinned test262 (2e58f87d8350), `language/eval-code/direct` has 88
failures, all of this one shape across plain, generator, async
generator and method functions; the arrow shapes beside them pass and
must keep passing — an arrow has no `arguments` object, so its
parameter eval declares the name in the arrow's own environment, as
its cases assert. A body eval, a `let arguments` in the eval text, an
indirect eval, and strict eval text (already a parse-time SyntaxError
here, as in Chromium) are all outside the rule. Probed differentially
against Chromium 158 before claiming: ordinary functions, methods and
class constructors throw; arrows, nested functions called from an
initializer, and body evals do not.

## Files

`src/js/JsEval.cpp` (the parameter environment and
`EvalDeclarationInstantiation` in `run_program`; #1474 also names this
file for the object spread — a different region),
`include/litebird/js/JsInterpreter.hpp` (the environment flag that
marks an ordinary function's parameter environment)

## Described in

Phase 1694 / finding 1694; ECMA-262 §19.2.1.4
`EvalDeclarationInstantiation`; test262
`language/eval-code/direct/*-declare-arguments*` at the pinned commit.
