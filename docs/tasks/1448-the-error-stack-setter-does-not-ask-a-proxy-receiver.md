# The `Error.prototype.stack` setter does not ask a proxy receiver, and compares against the wrong realm's prototype

**The `Error.prototype.stack` setter (ECMA-262 Annex B,
SetterThatIgnoresPrototypeProperties) compared the receiver against the
*current* realm's `%Error.prototype%`, and wrote a proxy receiver's own cell
map directly without ever invoking a trap.** Five test262 tests in
`built-ins/Error/prototype/stack/` failed on it, measured 27 December 2026 at
the pinned commit `2e58f87d8350` (88 of the directory's 93 tests passed):

- `setter-receiver-is-proxy`, `setter-proxy-trap-throws`,
  `setter-proxy-trap-rejects` and `setter-proxy-wrapping-prototype`: the spec
  asks `[[GetOwnProperty]]` first, then `CreateDataPropertyOrThrow` or
  `[[Set]]` with Throw=true, so a proxy's `getOwnPropertyDescriptor`,
  `defineProperty` and `set` traps all fire and their refusals and throws
  propagate. The engine's fast path invented an own `stack` in the proxy
  cell's map, so no trap was ever invoked and nothing was refused.
- `setter-cross-realm`: realm A's setter called on realm B's
  `Error.prototype` missed its SameValue check (it asked the current realm's
  intrinsics, not the prototype the accessor was installed on), found realm
  B's own accessor descriptor, and called realm B's setter on realm B's
  prototype — which missed its check the same way, forever, until the call
  stack ran out: a RangeError where the spec's TypeError (realm B's) belongs.

All three defects are in `install_error_stack_accessor` in
`src/js/JsOps.cpp`, fixed in Phase 1448; the directory is 93/93 and the whole
graded test262 set gained the five tests and lost none (15,609 → 15,614 of
15,686). [phase](../phases/1448-the-stack-setter-asks-the-receiver-first.md),
[finding](../findings/1448-the-stack-setter-compared-against-the-wrong-realm-and-skipped-the-proxy.md).

## Files

`src/js/JsOps.cpp` (the setter in `install_error_stack_accessor`),
`tests/suites/1448-the-stack-setter-asks-the-receiver-first.cpp`.

## Described in

ECMA-262 Annex B, `sec-set-error.prototype.stack` and
SetterThatIgnoresPrototypeProperties; test262
`built-ins/Error/prototype/stack/setter-*` at the pinned commit.
