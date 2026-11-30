# Phase 621 — the ECMA globals that are not constructors refuse new

Task: AGENTS.md row 18, "The rest of the native functions the standard gives
no `[[Construct]]` are still treated as constructors" (found by the Phase 599
audit); finding 621; agent Sorrel.

## What was wrong

`eval`, `decodeURI`, `decodeURIComponent`, `encodeURI`, `encodeURIComponent`,
`escape` and `unescape` had no `not_constructor` mark, so `new eval()`,
`Reflect.construct(decodeURI, [])` and `class X extends escape {}` all
constructed where §19.2.1.1, §18.2.6.2/§18.2.6.3 and B.2.1/B.2.2 give the
functions no `[[Construct]]`. Node v22.22.3 answers every one of them with
`function <name>() { [native code] } is not a constructor`, and jsdom refuses
`eval` the same way.

## What the re-measurement found — the audit's list was partly the trap

The row's list also named the timer globals and `structuredClone`, on the
strength of a measurement that asked Node for `new setTimeout()` and read the
`TypeError` as the construct refusal. The TypeError is the **body's**
argument validation: Node's timers, `structuredClone`, `queueMicrotask`,
`atob` and `btoa` all carry an own `prototype` (they are constructors by
construction, JS functions with bodies that validate), and jsdom constructs
its timers too. The engine agreed with both oracles all along. The
discriminator that does not misread: an own `prototype` property, or the
message's wording — "is not a constructor" is the refusal, an argument
message is the body. (The same misread was caught twice in this phase's own
first probe, which is why the finding and the suite both state it.)

Two measured divergences from Node stay, deliberately, as body questions and
not this row's: this engine's `setTimeout`/`setInterval` answer a missing
callback with 0 where Node throws (jsdom sits quietly too), and this
engine's native functions carry no own `prototype` at all where Node's JS
functions carry one.

## What changed

1. **The seven ECMA globals are marked non-constructors** (Phase 599's
   payload mark): the six URI/escape globals in `src/js/BuiltinsString.cpp`
   and `eval` in `src/js/JsInterpreter.cpp` — the function is kept as well
   as installed, so the mark covers the direct-call `eval` object too.
2. **`js_construct`'s built-in path makes the ordinary base** (`src/js/
   JsOps.cpp`): a native called through `new` whose body answers a primitive
   gets the base object, per §10.2.3.4 step 12 — `new clearTimeout()` and
   `Reflect.construct(clearTimeout, [])` are objects here as they are in
   Node, not the `undefined` its body answers. The base takes the
   function's `prototype` when it carries one, as the script path takes
   new.target's. Script functions were already right; the suite's controls
   asked the question and the construct path answered it.

## What was measured

- `tests/suites/621-ecma-globals-that-are-not-constructors-refuse-new.cpp`
  (647 suites): `new`, `Reflect.construct` and `class X extends f {}` for
  each of the seven, the calls still answering (`eval('1 + 2')` is 3,
  `escape('a b')` is `a%20b`), the direct-call `eval` object refusing and
  the indirect one writing the global, the bound-function control, the
  timer/`structuredClone` constructibility controls, and the Phase 599 set
  untouched. Red on the old tree: "eval refuses new: returned non-true",
  asserted at line 69.
- Node v22.22.3 probes: `proto=false` and "is not a constructor" for the
  seven; `proto=true` for `setTimeout`/`setInterval`/`clearTimeout`/
  `clearInterval`/`queueMicrotask`/`structuredClone`/`atob`/`btoa`/`fetch`,
  which construct (three of them throwing from their bodies on empty
  arguments). jsdom 29: constructs its timers, refuses `eval`.
- `make test` 647; js-conformance 1153/1158, dom-conformance 678/678, WPT
  9570/9824 — unchanged.
- test262 (pin `2e58f87d8350ad…`): 15,390 → **15,400**/15,686 (+10, 0 lost) —
  the refusals and the construct base move the cases that called a native
  through `new` and read the body's primitive back.

## Still open

- The refusal message is the engine's (`function is not a constructor`)
  where Node spells the function out
  (`function decodeURI() { [native code] } is not a constructor`) — Phase
  599's wording, asserted in the contains-form, left as it is here.
- A `setTimeout` whose first argument is not a function answers 0 where
  Node's body throws; jsdom agrees with the engine. Web IDL would throw.
