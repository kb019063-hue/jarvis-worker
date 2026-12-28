# Phase 1379 — the host's constructors have a prototype

**Phase 1379** ([task](../tasks/what-a-function-is-in-small.md), finding
[1379](../findings/1379-a-native-without-a-prototype-answered-false.md))
gives the three host constructors that were installed without one —
`Worker`, `IntersectionObserver`, `ResizeObserver` — a per-realm interface
prototype object, and removes the escape hatch in `instanceof` that their
absence had forced: a native function whose `prototype` is not an object
answered `false` where the language throws. Every function answers the
same way now, script or native, and the matrix was read from Node
v22.22.3 line by line before the hatch came out. `WebSocket` had already
gained its prototype in Phase 756, and `Headers`, `Response` and `Request`
in Phase 173; the row's Note asked for exactly these three.

## What was wrong

`js_ordinary_has_instance` threw for a script function with no object
`prototype` — Phase 114 made sure of that — but had a special case for a
native: `if (proto.type == Undefined && !function.function_data()) return
false`. The comment said why: three of the host's constructors had no
`prototype` at all, and `o instanceof IntersectionObserver` must not start
to throw. So `{} instanceof Worker` answered `false` (the language asks
for `Worker.prototype`, finds nothing, and throws), `{} instanceof
Math.max` answered `false` where Node v22.22.3 throws, and the operator's
answer depended on whether the right-hand side happened to be a script
function.

The row's Note blamed `1 instanceof Math.max` for this too, and that part
does not survive measurement: Node answers `false` there as well. The
`instanceof` operator returns `false` for a primitive left-hand side
before the right-hand side's `prototype` is asked for, on both engines.
The divergence was only ever on an *object* left-hand side.

Two of the row's other residuals were stale before this phase began: the
three `AsyncFunctionPrototype-is-not-callable` tests and its relatives
pass — `built-ins/AsyncFunction` 18/18, `built-ins/GeneratorFunction`
23/23, `built-ins/AsyncGeneratorFunction` 23/23 on the pinned corpus —
and `WebSocket.prototype` has existed since Phase 756.

## What the phase does

- **A per-realm interface prototype object for each of the three.** The
  constructors moved out of the two `JsInterpreter` lambdas into
  `make_intersection_observer_constructor` and
  `make_resize_observer_constructor` beside their classes, and
  `WorkerObject::create_constructor` grew the same shape: a plain object
  carrying `constructor` (hidden, `js_define_hidden`) and the interface's
  `@@toStringTag`, handed to the constructor twice over — as its own
  `prototype` property and through `set_payload_captured`. The body never
  holds the prototype in the lambda (a `JsValue` inside a `std::function`
  is a handle the collector cannot count, finding 792); it reads
  `JsValue::current_captured()` the way `js_bind_this` does, and sets the
  instance's `[[Prototype]]` from it at construction. Reading the property
  *then* means a `delete` of `ctor.prototype` before a later `new` leaves
  the object on the realm's default rather than on a stale pointer.
- **The escape hatch is gone.** `js_ordinary_has_instance` now throws for
  every function whose `prototype` is not an object —
  `Function has non-object prototype '…' in instanceof check`, V8's words,
  which Node v22.22.3 also says. What keeps `1 instanceof Math.max` at
  `false` is the operator's own earlier return for a primitive left-hand
  side, which the function never reaches.
- **`extends` works for the three**, now that they have a `prototype` for
  Phase 403's refusal to read: `class X extends IntersectionObserver {}`
  is accepted, `new X()` hangs under `X.prototype` with the interface's
  methods on it — the path a `Headers` subclass already took through
  `js_construct`'s read of `new.target.prototype` — and both `instanceof`
  answers are true.
- **One recorded expectation flips with it.** `tests/test_suite.cpp`'s
  `js_a_function_is_the_prototype_of_a_function` asserted `false` for
  `[] instanceof Function.prototype`, quoting the hatch in its comment.
  Node v22.22.3 answers `TypeError` there, so the assertion now says so.

## Measurements

The matrix, engine against Node v22.22.3, before and after:

| ask | Node | engine before | engine after |
|---|---|---|---|
| `1 instanceof Math.max` | `false` | `false` | `false` |
| `{} instanceof Math.max` | TypeError | `false` | TypeError |
| `{} instanceof ({ m() {} }).m` | TypeError | TypeError | TypeError |
| `{} instanceof F`, `F.prototype = 5` | TypeError | TypeError | TypeError |
| `1 instanceof F`, `F.prototype = 5` | `false` | `false` | `false` |
| `delete Boolean.prototype; {} instanceof Boolean` | `false` | `false` | `false` |
| `D.prototype = undefined; {} instanceof D` | `false` | `false` | `false` |

(The last two are `false` on both engines because neither engine lets the
assignment or deletion happen: `Boolean.prototype` is a frozen boxed
`Boolean` and `Date.prototype` is non-writable, in Node as here.)

The host side, asserted by
[`tests/suites/1379-a-native-without-a-prototype-throws-in-instanceof.cpp`](../../tests/suites/1379-a-native-without-a-prototype-throws-in-instanceof.cpp):
all three constructors have a `prototype` whose only own property is
`constructor` (the shape Phase 173's `Headers.prototype` has), the round
trip holds, `Object.prototype.toString` answers
`[object IntersectionObserver]` / `[object ResizeObserver]`, an instance
answers for itself, a foreign object is `false`, and a subclass's
instances answer for the subclass.

## What it cost

`make test` 1,203 suites plus the cross-origin 114, my suite alone in the
sanitizer build; test262's pinned corpus (`built-ins language annexB`,
2e58f87d8350) **40,870 → 40,870, 0 gained, 0 lost** in a paired
two-binary run against the branch point — the row's residual had no
test262 case to win, the operator's throwing path being covered for
script functions since Phase 114 and the host constructors having no
test262 tests at all (they are Web IDL, and this tree's WPT has no
observer or worker files). js-conformance 1,201/1,203, dom-conformance
678/678, url 1,188/1,188, xml 1,718/1,718, WPT 10,128/10,384 with 0
unlisted, diff-trees and diff-xml 0 differences, fuzz 0 findings.

## Files

`src/js/JsOps.cpp` (`js_ordinary_has_instance`), `src/js/Worker.cpp`
(`create_constructor`), `src/dom/IntersectionObserver.cpp`,
`src/dom/ResizeObserver.cpp` (the constructors, beside their classes),
`src/js/JsInterpreter.cpp` (the two lambdas removed), the two dom
headers, `tests/suites/1379-a-native-without-a-prototype-throws-in-instanceof.cpp`,
`tests/test_suite.cpp`

## Described in

ARCHITECTURE.md §9; Phase 114, Phase 173 (finding 177), Phase 403,
Phase 756; the Note of
[`what-a-function-is-in-small.md`](../tasks/what-a-function-is-in-small.md);
§7.2.3.1 OrdinaryHasInstance, Web IDL §3.7.4
