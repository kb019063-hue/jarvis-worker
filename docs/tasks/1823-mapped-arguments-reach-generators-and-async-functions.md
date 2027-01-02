# A generator's or async function's parameters are not mapped to its arguments object

**Done in Phase 1823** ([phase](../phases/1823-mapped-arguments-reach-generators-and-async-functions.md),
[finding](../findings/1823-the-mapping-stopped-at-ordinary-functions.md)):
`make_arguments_object` excluded generators and async functions from the
§10.4.4.7 mapped arguments object, so in a sloppy generator or async
function with simple parameters a write to `arguments[i]` did not reach the
parameter and a write to the parameter did not reach `arguments[i]` —
`function* g(a) { arguments[0] = 32; yield a; }` yielded the passed value
where Node yields 32. The exclusion was two words in one condition in
`src/js/JsEval.cpp`; for simple parameters the generator/async paths bind
parameters in the same environment as ordinary calls, so the mapped exotic
worked there unchanged, and its `shared_ptr` environment is held by the
generator frame / async continuation exactly as by an ordinary frame.

Whole graded test262 set (pinned `2e58f87d8350`), before/after binaries:
42,363 → 42,365 pass, 2 gained, 0 lost — `formal-parameters-after-
reassignment-non-strict` and `evaluation-mapped-arguments`. An async
generator probe answers `7,8` as Node does (`1,7` before). Strict,
non-simple-parameter and method functions stay unmapped, pinned as
controls in `tests/suites/1823-mapped-arguments-reach-generators-and-async-functions.cpp`
(red on the base binary, green after). The two `arguments-object` failures
left in those directories are the Annex B `caller` pair, a separate
mechanism.

## Files

`src/js/JsEval.cpp` (`make_arguments_object`),
`tests/suites/1823-mapped-arguments-reach-generators-and-async-functions.cpp`

## Described in

ECMA-262 §10.4.4 (FunctionDeclarationInstantiation) and §10.4.4.7
(CreateMappedArgumentsObject); test262
`language/expressions/yield/formal-parameters-after-reassignment-non-strict`
and `language/statements/async-function/evaluation-mapped-arguments` at the
pinned commit.
