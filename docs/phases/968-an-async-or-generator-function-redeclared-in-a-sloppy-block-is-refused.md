# An async or generator function redeclared in a sloppy block is refused

**Phase 968, [finding 968](../findings/968-every-function-counted-as-plain.md).**
In a sloppy block two plain functions of one name are one `var` binding and
the later wins (Annex B.3.2) — but an async function, a generator, and an
async generator are lexical names there whatever the mode, so any pair with
one of them in it is a duplicate. Phase 747's checker exempted function
pairs whatever their kind: `is_block_function` counted same-named functions
and asked only whether a `let`/`const`/`class` stood beside them, never
whether the functions themselves were plain. So `{ async function f() {}
function f() {} }` parsed and ran, in blocks and across `switch` cases
alike.

## What changed

- `is_block_function` (`src/js/JsParser.cpp`) returns false when any
  same-named function is async or a generator: the sloppy exemption holds
  only for two or more plain functions with no lexical declaration of the
  name beside them. The `switch` shares the block's checker through its
  scratch scope (`check_scope_bindings(scratch, false, nullptr)`), so both
  sites flip together.
- Untouched: the function-body branch, where Node parses every pair — all
  four kinds are `var` names at the top level of a function body — and the
  strict path, which refused plain pairs already.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-base-5ada --binary now=build/litebird --jobs 2
  language/block-scope language/statements` —
  **9,287 → 9,317 of 9,524 (97.8%), 30 gained, 0 lost**: exactly the 15
  `block-scope/syntax/redeclaration` and 15 `switch/syntax/redeclaration`
  cases, the whole 4×4 kind matrix but plain-plain.
- **test262, whole suite:** the paired run over `built-ins language annexB`
  with frozen binaries reads **38,670 → 38,700 of 47,967 (80.7%), 30
  gained, 0 lost**: the same 30 (the set diff against the targeted run is
  empty). Earlier pairs on older bases read 38,207 → 38,237 (base
  `5ada25f`) and 38,605 → 38,635 (base `814a58c`), the identical 30 each
  time; the merges moved the base by main's own gains and the tree by the
  same. One flaky `length-excessive-throws` timeout on the before tree
  (failing content on the merged tree). Recorded in `docs/metrics.json`
  (`make metrics` republishes `t262.full`).
- **Node v22.22.3 differential probes:** the 16 kind-pairs in both orders
  across both sites in both modes — 64 verdicts — print **identical
  output** under Node and this build (`P` only for sloppy plain-plain, `S`
  everywhere else); the `main` baseline differs on 30 of the 64. The
  function-body pairs parse in both, as they did before.
- **Unit suites:** new `tests/suites/968-an-async-or-generator-function-
  redeclared-in-a-sloppy-block-is-refused.cpp` pins the refuses (eight
  block pairs, four switch pairs, strict controls) and the accepts (sloppy
  plain pairs, all four function-body pairs) and passes alone and under
  `make -j2 asan-suite` with no ASan/UBSan findings. `make -j2 test`: all
  919 suites pass (914 on the branch, plus main's five — 961, 962, 958,
  955, 965 — all passing with it), with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158; `make
  dom-conformance` stays 678/678.

## Scoped out

- **Strict legacy octal and numeric separators.** 26 octal + 30 separator
  negative tests — the lexer, not the checker. The next phase in row 68's
  family.
- **For-head rules, expression crumbs, `let` in a block, the restricted
  global.** Three for-head tests, the arrow-ASI / `?.`-template / `` `\8` ``
  crumbs, `let` as an identifier in a block (positive defect), and the
  runtime `let undefined` global collision — each its own mechanism, left
  for its own phases.
