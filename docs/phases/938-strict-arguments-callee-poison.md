# Strict arguments get the `callee` poison pill, and the thrower is frozen

**Phase 938, finding 938.** A strict function's `arguments` had no own `callee`
at all: `arguments.callee` answered `undefined`, `hasOwnProperty` said
`false`, and `Object.getOwnPropertyDescriptor(arguments, 'callee')` was
`undefined`. The language has the realm's %ThrowTypeError% there instead, as
getter and setter of a non-enumerable, non-configurable accessor — reading it
throws, writing it throws, deleting it is refused. Sloppy code with
non-simple parameters (a default, a pattern, a rest) wrongly kept the sloppy
data `callee` too, since the unmapped shape was keyed on strictness alone.
And %ThrowTypeError% itself, reached off `%Function.prototype%`, was
extensible with configurable `name`/`length`, where test262 pins it frozen
with both locked (`name ''`, `length 0`, own keys exactly
`length,name`, prototype `%Function.prototype%`, no own `caller`/`arguments`,
not constructible).

## What changed

**1. Unmapped arguments carry the poison `callee`** (`src/js/JsEval.cpp`,
`make_arguments_object`).

The sloppy data `callee` (writable, configurable, holding the function) is
now installed only when the function is sloppy *and* has simple parameters —
the same `node.simple_params` (identifiers only: no defaults, rest or
patterns) that already gates the §10.4.4.2 parameter mapping, which keeps its
narrower condition untouched. Every other shape — strict code of any kind,
sloppy code with non-simple parameters — defines an own `callee` accessor
with flags `0` (non-enumerable, non-configurable, no value) whose getter and
setter are the realm's %ThrowTypeError%, read back off
`%Function.prototype%`'s installed `caller` accessor so the realm keeps
exactly one thrower function. `caller` is deliberately absent on both shapes:
test262's `arguments-caller.js` is titled "arguments.caller does not exist",
and Node agrees. Arrows never reach this code (both call sites already guard
`!is_arrow`), and sloppy simple methods, generators and async functions keep
the data `callee` they had, as Node does.

**2. %ThrowTypeError% is frozen with locked `name`/`length`**
(`src/js/JsInterpreter.cpp`, the poison-pill block of realm setup).

Three lines where the thrower is made: `length` and `name` go from
`Configurable` to flags `0`, and the cell becomes non-extensible. Nothing
else in the realm touches the thrower afterwards, and no other native shares
the block, so the integrity is the thrower's alone. (#919 also names this
file; its hunks are in `load_page`/`load_xml_page`, a thousand lines away.)

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-main-3b6e1d5 --binary now=build/litebird --jobs 2
  built-ins/ThrowTypeError language/arguments-object` —
  **239 → 256 of 277 (92.4%), 17 gained, 0 lost**: all 13
  `built-ins/ThrowTypeError` cases (extensible, forbidden-arguments,
  forbidden-caller, frozen, is-function, length, name, property-order,
  prototype, throws-type-error, and all three unique-per-realm identity
  cases) plus `10.6-13-c-1-s`, `10.6-13-c-3-s`, `10.6-14-c-4-s` and
  `10.6-2gs`. The 21 still failing are the mapped-arguments exotic family
  (14, filed as `docs/tasks/938-mapped-places-lose-their-value-on-a-partial-redefine.md`),
  one `$262` cross-realm case, and six error-kind/message cases outside this
  defect.
- **test262, whole suite:** the paired run over `built-ins language annexB`
  with frozen binaries reads **38,040 → 38,058 of 47,967, 18 gained,
  0 lost** (`fail 9,901, skip 8`): the 17 above plus
  `language/statements/class/strict-mode/arguments-callee.js`, the same
  defect through class-heritage strictness. The `main` baseline reproduces
  the ledger's 38,040 to the test. Recorded in `docs/metrics.json` (`make
  metrics` republishes `t262.full`).
- **Node v22.22.3 differential probes:** 10 blocks (thrower identity and
  full shape, strict descriptor, access/set/delete/defineProperty refusal,
  `caller` absence, sloppy data `callee` with live mapping, sloppy
  non-simple poison, strict and sloppy methods/generators) print
  **byte-identical output** under Node and this build; the `main` baseline
  differs on 7 of the 10.
- **Unit suites:** new `tests/suites/938-strict-arguments-callee-poison.cpp`
  pins all ten blocks and passes alone and under `make -j2 asan-suite` with
  no ASan/UBSan findings. Two older suites pinned the wrong answer and were
  updated where they stand: 372 asserted strict code has *no* `callee`
  ("nothing owns the name") and now pins the accessor's shape and throw;
  744's strict half read `typeof arguments.callee` as `'undefined'` and now
  records the `TypeError`. `make -j2 test`: all suites pass (889 on this
  tree, plus the new one), with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158 (its 4 misses are
  `Proxy`, BigInt, and the two symbol-key cases).

## Scoped out

- **Mapped places lose their value on a partial redefine.** After
  `Object.defineProperty(arguments, "0", {configurable: false})` the engine
  keeps the mapping for `delete` and the parameter but reads the place as
  `undefined` (`false,1,` where Node answers `false,1,1`): 14
  `language/arguments-object/mapped/*` cases. The define path of the
  `MappedArguments` exotic, not the `callee` shape. Filed as
  `docs/tasks/938-mapped-places-lose-their-value-on-a-partial-redefine.md`.
- The remaining `language/arguments-object` failures (two `Invalid array
  length` error kinds, two `S10.6_A5` cases, two `10.6-13-a` cases) are
  separate defects with their own messages, left for their own phases.
