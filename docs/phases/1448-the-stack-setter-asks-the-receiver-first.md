# The `Error.prototype.stack` setter asked the receiver properly, in its own realm

**Phase 1448, finding 1448.** The setter is Annex B's
SetterThatIgnoresPrototypeProperties (`src/js/JsOps.cpp`,
`install_error_stack_accessor`), and it had three defects against that
algorithm, measured against test262 at the pinned commit `2e58f87d8350` on
27 December 2026. All five failures were in
`built-ins/Error/prototype/stack/`:

| test | before | after |
| :--- | :--- | :--- |
| `setter-receiver-is-proxy` | traps never invoked | `[[GetOwnProperty]]`, then `[[DefineOwnProperty]]` |
| `setter-proxy-trap-throws` | trap throw swallowed | the trap's own error propagates |
| `setter-proxy-trap-rejects` | refusal ignored | TypeError |
| `setter-proxy-wrapping-prototype` | no trap invoked | gOPD, then the `set` trap |
| `setter-cross-realm` | RangeError (call stack exhausted) | realm B's TypeError |

The directory went 88/93 → 93/93; the graded set (the runner's 21 default
directories, 15,686 tests) went 15,609 → 15,614, five gained and none lost.
`make test` passes all 1,246 unit suites, the new one among them.

## What changed (`src/js/JsOps.cpp`, the setter only)

**1. The home object is captured, not re-asked.** The SameValue check
compared the receiver against `JsIntrinsics::get().error_protos[Error]` —
the *current* realm's `%Error.prototype%`. Realm A's setter on realm B's
prototype therefore passed the check, found realm B's accessor descriptor by
the ordinary own-property walk, and called realm B's setter with realm B's
prototype as `this`; realm B's setter asked the current realm (still A) the
same wrong question and called itself, until the native call stack ran out.
The setter now captures the `home` prototype pointer of the realm it was
installed on, once, at install time.

**2. A proxy receiver takes the spec's road.** Steps 3–5 of
SetterThatIgnoresPrototypeProperties are `receiver.[[GetOwnProperty]]("stack")`,
then either `CreateDataPropertyOrThrow` or `Set(receiver, "stack", v, true)`.
For a proxy receiver the setter now does exactly that —
`js_proxy_get_own_property_descriptor`, then `js_proxy_define_descriptor`
with the `{value, writable: true, enumerable: true, configurable: true}`
descriptor and `should_throw` set, or `js_set_with_receiver` — so traps fire,
refusals become TypeErrors and trap throws propagate. Before, the fast path
took `receiver.property_cell(true)` (for a proxy, its own cell) and invented
the property in that map: no trap, no refusal, and the write landed on the
proxy object itself rather than through its target. Ordinary receivers keep
the fast path, which the other 88 tests in the directory already passed
through.

**3. The errors are the setter's realm's.** `js_throw_type_error` makes its
error in the current realm, so even with (1) fixed, realm B's setter threw
realm A's `TypeError` and `assert.throws(realmB.TypeError)` still failed on
the constructor. The setter captures its realm's `%TypeError.prototype%` at
install and throws through `js_throw_type_error(message, prototype)`, so
every refusal — non-object receiver, non-string value, home object,
non-extensible, getter-only, read-only, refused `[[Set]]` — is the setter
realm's TypeError, as a native function's errors are.

## Verification

`tests/suites/1448-the-stack-setter-asks-the-receiver-first.cpp` holds the
five shapes (and the home-object refusal, the ordinary-instance write, and
the non-string refusal), the cross-realm case through an iframe's
`contentWindow`. The test262 figures above are branch-before against
branch-after on the same binary build, `--json` diffed per test.

## Out of scope

The getter already answered from the `[[ErrorData]]` slot in any realm and is
untouched. The TypeErrors raised *inside* `js_proxy_define_descriptor`
itself still take the current realm (same-realm in every test that reaches
them); making them the setter's realm's is `BuiltinsProxy.cpp` work, and that
file has another pull request on it. The remaining graded failures include
sibling realm-confusion clusters — `built-ins/Function` internals ×4 and the
class private-brand-check realm tests ×12 — which are separate findings with
separate homes.
