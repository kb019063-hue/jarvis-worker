# Phase 862 — a clone refusal names the value

## What was wrong

`postMessage(Symbol('s'))` raised `DataCloneError: A symbol could not be
cloned.` where Node v22.22.3 raises `Symbol(s) could not be cloned.`, and
`postMessage(new WeakMap())` said `A WeakMap could not be cloned.` where Node
says `#<WeakMap> could not be cloned.`

The refusal is `unsupported()` in `src/js/JsOps.cpp`, and it had two branches:
a function got its own words (Phase 695), and **every other value** got the
same sentence built from a kind — `"A " + unsupported_clone_kind(value)`. A
kind is all that sentence can carry, and Node's sentence carries the *value*.

`structuredClone` has a second refusal, its own, in `src/js/BuiltinsObject.cpp`,
which said `a host or exotic object` for every class it does not clone. So a
symbol was named twice in the two ways, and neither named it the way Node does.

## What was done

Each refusal now quotes the value, falling back to the kind only for a value
that has no words of its own.

- **A symbol** is quoted by its own description — `Symbol(s)`, `Symbol()`,
  `Symbol(a b)`, `Symbol(Symbol.iterator)` — in all three entry points.
- **A `WeakMap`, a `WeakSet` and a `Promise`** are quoted in the inspection
  form Node prints, `#<WeakMap>`, because that is what Node prints.
- **The function case is unchanged**, which is the check that the change did
  not reach further than the value it was for.
- `structuredClone`'s refusal names the class it refused, where it used to say
  "a host or exotic object" for all of them.

## Verification

- `tests/suites/862-a-clone-refusal-names-the-value.cpp`: nine cases × three
  entry points (`MessagePort.postMessage`, `Window.postMessage`,
  `structuredClone`), plus nine values that must still clone and a round trip —
  **37 checks**, each written against Node v22.22.3's measured answer.
- **It fails at the first `MessagePort` case without the fix** (`A symbol`
  against `Symbol(s)`).
- `./build/test_suite`: **838/838** suites.
- `make diff-computed`: 54 disagreements, ledger exact — this phase touches no
  CSS.
- `make conformance`: 1973/1973 on 62 files.
- `make reftests`: no regression.
- `check_docs` / `check_suites` / `check_rows`: 0 failures.

## What is left, and what it is not

This is the wording of a refusal, and the wording is all it is: the set of
values that can be cloned, and the values that cannot, is exactly what it was.
A `Proxy` still refuses as a host object because this engine has no `Proxy`
yet, and that is a different row.

## What the landing session measured, and what it left

The lander held this head against Node v22.22.3 on 37 values and found a
`WeakMap`, a `WeakSet`, a `Promise`, a `WeakMap` nested in an object, and
`postMessage(Symbol('pm'))` refused in Node's words. It named three cases that
still differ, and none of them is this row:

- **A generator object** says `A Generator could not be cloned.` where Node
  says `[object Generator] could not be cloned.` — a generator has no
  inspection form here to quote, which is a different row.
- **A function of more than about a hundred characters** is quoted whole where
  Node cuts its source with `...<omitted>...`.
- **`WeakRef`** this engine does not have at all.

A page that clones one of those still gets a refusal that names the kind, which
is what every refusal did before this phase. They are recorded here so the next
row starts from the measurement rather than from the text.
