# Private-name serials are the process's, not one interpreter's

**Phase 1490, finding 1490.** A private name is stored under a key of the form
`"\x01<serial>:<name>"`, minted when its class is evaluated
(`JsInterpreter::define_class` in `src/js/JsEval.cpp`: `"\x01" +
std::to_string(++m_next_private_id) + ":"`). The serial came from a member
that began at 0 in every `JsInterpreter`, and a realm is an interpreter — so
the first class each realm evaluated minted serial 1, and `#m` in realm 1 and
`#m` in realm 2 were one slot. An instance built by realm 2's class therefore
passed realm 1's brand check (`JsValue::get_private` asks only whether the
slot is there), and realm 1's private method ran on it.

Ten test262 tests failed on exactly that, all in
`language/expressions/class`: `private-{method,getter,setter}-brand-check-
multiple-evaluations-of-class-realm{,-function-ctor}` and
`private-static-{field,getter,setter}-multiple-evaluations-of-class-realm`
and `private-static-method-brand-check-multiple-evaluations-of-class-realm`.
Measured at the pinned commit `2e58f87d8350` on base `9ce18dc`, the graded
set (the runner's 21 default directories) went 15,629 → 15,639 of 15,686 with
this change: ten gained, none lost, and the ten are the ten above.

## What changed

One declaration, `include/litebird/js/JsInterpreter.hpp`:

```cpp
static inline std::atomic<uint64_t> m_next_private_id{0};
```

was `uint64_t m_next_private_id{0};`. The minting site is unchanged —
`++m_next_private_id` on an atomic integral yields the new serial — as is
everything that consumes or stores the keys: the class scope's bindings, the
field/method installation, and the brand check itself. The counter is atomic
because interpreters run on more than one thread (workers); a plain shared
counter would be a data race, and this header already keeps its registry lock
the same way. No other file changes, and `src/js/JsEval.cpp` — which another
open pull request (#1474) also touches — is not touched at all.

## Verification

`tests/suites/1490-private-brand-is-not-shared-between-realms.cpp` holds the
shape in three realms' worth of frames: a private method and a private getter
each refusing a foreign instance while answering their own, and two
evaluations of one class expression in a single realm still two brands. The
test262 figures above are branch-before against branch-after on the same
build, diffed per test from `--json`.

## Out of scope

The sibling cross-realm clusters in the graded set are separate findings with
separate homes: the four `built-ins/Function` realm-error tests (the error
constructor taken from the wrong realm on `apply` and on derived-constructor
`this` misuse), and the subclass-`SharedArrayBuffer` pair now held by #1376.
The `accessor` field grammar and the decorator-syntax tests are parser work,
also separate.
