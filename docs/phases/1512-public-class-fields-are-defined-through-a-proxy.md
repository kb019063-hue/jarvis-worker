# Public class fields are defined through a proxy

**Phase 1512** takes two of the 47 failures left in the pinned test262
graded set (2e58f87d8350, 15,639/15,686): a public class field whose
receiver is a proxy. §7.3.14 `DefineField` step 9.b is
`CreateDataPropertyOrThrow` — `[[DefineOwnProperty]]` with the full data
descriptor `{value, writable:true, enumerable:true, configurable:true}` —
but `JsInterpreter::initialize_fields` (`src/js/JsEval.cpp`) installed the
field with `JsValue::create_data_property`, which writes the receiver's
own cell map directly. Phase 651 built that path for the refusal an
ordinary closed or frozen receiver owes, and there the two operations
agree. Over a proxy they do not: no `defineProperty` trap fired, a
throwing or falsish trap was never asked, and the field landed in the
proxy's own cell where a `[[Get]]` through the proxy — answering from the
target — read `undefined`. Measured against Chromium 158. The suite is
[`tests/suites/1512-public-class-fields-are-defined.cpp`](../../tests/suites/1512-public-class-fields-are-defined.cpp).

## What changed

In `initialize_fields`, a public field whose receiver `js_value_is_proxy`
goes through `define_from_descriptor` with the full data descriptor and
`should_throw=true`: the trap is asked with the descriptor
`FromPropertyDescriptor` builds (keys `value,writable,enumerable,
configurable`, as Chromium hands it over), a throwing trap propagates its
own error out of the construction, a falsish trap is the proxy TypeError
(`'defineProperty' on proxy: trap returned falsish for property 'f'`),
and no `[[Set]]` is consulted. An ordinary receiver keeps the Phase 651
path exactly — `create_data_property` refusing on a closed or frozen
object — so no ordinary-receiver behaviour moves.

Scoped deliberately out: the private half of the same neighbourhood.
Pinned test262's `nonextensible-applies-to-private` cases
(`private-class-field-on-nonextensible-objects`,
`private-class-field-on-nonextensible-return-override`) expect
`PrivateFieldAdd` to refuse a non-extensible receiver, but Chromium 158
and Node v22.22.3 both still install private fields, methods and
accessors on a closed object — the behaviour Phase 651 measured and
kept, suite and all. The pinned suite is ahead of the reference browser
on this point; this phase follows the browser and leaves Phase 651
standing, noted in the suite and in the task row. Those two tests remain
among the graded set's failures, knowingly.

## Verification

- Differential probes against Chromium 158 (observable trap order and
  descriptor, throwing trap, falsish trap, symbol-keyed field, no set
  trap, private-on-closed installed): byte-identical answers after the
  change, lookup-message wording for the duplicate-private-brand case
  aside (Phase 651's own sentence, untouched).
- Pinned test262, full graded set, before/after binaries in one run:
  **15,639 → 15,641 of 15,686 (+2, 0 lost)** — the two gained are
  `language/statements/class/elements/class-field-is-observable-by-proxy`
  and `.../public-class-field-initialization-is-visible-to-proxy`.
  `language/statements/class` + `language/expressions/class` together:
  8,487/8,515, the 28 remaining being the pre-existing decorator-syntax,
  field-grammar, `SharedArrayBuffer` and private-nonextensible clusters.
- `make -j2 test`: all 1,297 engine suites pass (1512 and 651 among
  them); cross-origin suite 114/114. JS conformance corpus 1202/1203,
  the one failure being `iteration.dat`'s pre-existing `@@iterator`
  case, in an area this phase does not touch.
