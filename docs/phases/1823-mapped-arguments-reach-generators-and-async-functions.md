# Phase 1823: mapped arguments reach generators and async functions

**A sloppy generator or async function with simple parameters now gets the
mapped arguments object** ([finding 1823](../findings/1823-the-mapping-stopped-at-ordinary-functions.md),
[task](../tasks/1823-mapped-arguments-reach-generators-and-async-functions.md)):
`arguments[0] = 32; yield a` yields 32, and `a = 3` reads back through
`arguments[0]`, in generators, async functions and async generators alike.

Measured against the whole graded test262 set at the pinned commit
(`2e58f87d8350`) with the before-binary from the claim commit's base and this
head: **42,363 → 42,365 pass, 2 gained, 0 lost** (47,967 run, 830 skipped).
The two gained are
`language/expressions/yield/formal-parameters-after-reassignment-non-strict`
and
`language/statements/async-function/evaluation-mapped-arguments`. In the
three directories that hold them (`language/expressions/yield`,
`language/statements/async-function`, `language/arguments-object`):
396 → 398 of 400, the two failures left being the Annex B `caller` pair
(`10.6-13-a-2`, `10.6-13-a-3`), a different mechanism and already open
elsewhere. Suite
`tests/suites/1823-mapped-arguments-reach-generators-and-async-functions.cpp`
is red on the base binary at the generator cases and green after.

## What was wrong

`make_arguments_object` installed the §10.4.4.7 mapped exotic only under
`!node.is_arrow && !node.is_method && !node.is_generator && !node.is_async`.
The first two exclusions are the standard's (arrows have no `arguments`
binding of their own, and a method's is unmapped). The last two are not:
§10.4.4.7's conditions are a sloppy function with simple parameters, and a
generator or async function is an ordinary function for
FunctionDeclarationInstantiation — `arguments` is bound in its variable
environment before parameters are initialized, exactly as for a plain
function.

The exclusion bought nothing. For simple parameters there are no parameter
expressions, so `prepare_function_env` binds them in the same environment
`invoke_function` bound `arguments` in, for generators and async functions
as for ordinary ones; the mapped exotic, which reads and writes parameter
names through that environment, works unchanged. Its lifetime is also
already safe on those paths: the exotic holds the environment by
`shared_ptr`, the generator frame and the async continuation hold the
execution environment the same way, and environment pooling only recycles
an environment whose use count is one.

## The change

One condition in `src/js/JsEval.cpp`: the mapping is installed for a sloppy
simple-parameter function that is neither an arrow nor a method, generators
and async functions included. Strict functions, non-simple parameter lists
(defaults, destructuring, rest) and methods keep the unmapped object, which
the suite pins as controls.

Measured beside the graded set: an async generator
`async function* ag(a) { arguments[0] = 7; yield a; a = 8; yield arguments[0]; }`
over one argument answered `1,7` on the base binary and `7,8` after, as
Node answers. No test262 case in the graded set covers that shape; the code
path is the same `make_generator` one the yield case exercises.
