# Every function counted as plain

**Finding 968, Phase 968.** In a sloppy block two plain functions of one
name are one `var` binding and the later wins (Annex B.3.2) — but an async
function, a generator, and an async generator are lexical names there
whatever the mode, so any pair with one of them in it is a duplicate. Phase
747's checker exempted function pairs whatever their kind:
`is_block_function` counted same-named functions and asked only whether a
`let`/`const`/`class` stood beside them, never whether the functions
themselves were plain. So `{ async function f() {} function f() {} }` and
`{ function* f() {} function* f() {} }` parsed and ran, in blocks and
across `switch` cases alike, and 30 negative test262 tests failed with
*expected SyntaxError*.

The fix is one predicate: the exemption holds only when every same-named
function is plain. The `switch` shares the block's checker through its
scratch scope, so both sites flip together — the whole 4×4 kind matrix but
plain-plain, both orders, both sites.

What the fix pointedly does not touch is the function-body branch, where
Node parses every pair: `function g() { async function f() {} async
function f() {} }` runs, because all four kinds are `var` names at the top
level of a function body. The one-line change reads as a narrowing, but the
shape that matters is the asymmetry it preserves — lexical in a block, `var`
in a body — which is the same asymmetry Phase 747 built the two branches
for.
