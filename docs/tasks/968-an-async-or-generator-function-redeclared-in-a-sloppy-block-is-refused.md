# An async or generator function redeclared in a sloppy block is refused

In a sloppy block two plain functions of one name are one `var` binding and
the later wins (Annex B.3.2) — but an async function, a generator, and an
async generator are lexical names there whatever the mode, so any pair with
one of them in it is a duplicate-lexical SyntaxError. `{ async function f()
{} function f() {} }`, `{ function* f() {} function* f() {} }`, and the
thirteen other kind-pairs throw in Node v22.22.3, in a block and across the
cases of a `switch`, while `{ function f() {} function f() {} }` parses in
both. Phase 747's checker exempts function pairs whatever their kind
(`is_block_function` counts names, never kinds), so 30 negative test262
tests fail with *expected SyntaxError* — 15 `block-scope/syntax/
redeclaration` and 15 `switch/syntax/redeclaration`, the whole 4×4 matrix
but plain-plain.

The exemptions, which keep parsing: plain-plain pairs in sloppy blocks and
switches (later wins, as today); every pair in a function body, where all
four kinds are `var` names (`function g() { async function f() {} async
function f() {} }` parses in Node); strict plain-plain pairs in blocks,
which already throw. The work is rejections only, no acceptance changes.

**Done in Phase 968** ([phase](docs/phases/968-an-async-or-generator-function-redeclared-in-a-sloppy-block-is-refused.md),
[finding](docs/findings/968-every-function-counted-as-plain.md)): one
predicate in `is_block_function` — the sloppy exemption holds only when
every same-named function is plain — and the switch flips with the block
through the shared checker. All 30 flip, +30 with 0 lost on the paired run.

**Still open:** the rest of row 68's negative-parse family: strict legacy
octal and numeric separators (26 + 30 — the lexer); three for-head rules;
expression crumbs (arrow ASI, `?.` before a template, untagged `` `\8` ``);
`let` used as an identifier in a block (positive defect); the runtime `let
undefined` global collision (1 test).

## Files

`src/js/JsParser.cpp` (the `is_block_function` exemption),
`tests/suites/968-*.cpp`

## Described in

ECMA-262 §14.2.1 (block early errors), §14.12 (switch early errors), Annex
B.3.2; test262 `language/block-scope/syntax/redeclaration/*`,
`language/statements/switch/syntax/redeclaration/*`;
`tools/conformance/run_test262.py`

## Note

The exemption is one predicate away from right: `is_block_function` already
returns false when a `let`/`const`/`class` of the name is there too, and now
it returns false when any same-named function is async or a generator. The
switch shares the block's checker through its scratch scope, so both sites
flip together; the function-body branch is untouched — Node parses every
pair there.
