# Finding 1379: a native without a prototype answered false

**Finding 1379** ([phase](../phases/1379-the-hosts-constructors-have-a-prototype.md)):
`instanceof` had two answers for the same question. A script function
whose `prototype` was not an object threw the language's TypeError —
Phase 114 made sure of that — while a *native* function with no
`prototype` at all was let off with `false`:

```cpp
if (proto.type == JsType::Undefined && !function.function_data()) return false;
```

The comment above it named the reason: three of the host's constructors
(`Worker`, `IntersectionObserver`, `ResizeObserver`) were installed
without a `prototype`, and `o instanceof IntersectionObserver` must not
start to throw. One missing property on three constructors had become a
rule about every native function in the language.

## How it showed up

- `{} instanceof Worker` answered `false`. The language asks for
  `Worker.prototype`, finds nothing, and throws a TypeError; the engine
  never asked.
- `{} instanceof Math.max` answered `false` where Node v22.22.3 throws —
  `Math.max` has no `prototype` either, and Node's answer for an object
  left-hand side is the same throw a script method gets.
- `[] instanceof Function.prototype` answered `false`, which
  `tests/test_suite.cpp` recorded as the expected answer, comment and
  all. Node says `TypeError`.

The row's Note offered `1 instanceof Math.max` as the example of the
divergence, and that one does not diverge: Node answers `false` too. The
operator returns `false` for a primitive left-hand side *before* the
right-hand side's `prototype` is read, so `1 instanceof Math.max` never
reaches the question on either engine — while `({} instanceof Math.max)`
does and throws on Node. The whole matrix was read from Node v22.22.3
before the hatch came out; the phase doc has the table.

Two neighbouring answers that look like they should move, do not:
`delete Boolean.prototype` and `D.prototype = undefined` leave
`instanceof` at `false` on both engines, because neither engine lets the
change happen — `Boolean.prototype` is a frozen boxed `Boolean` and
`Date.prototype` is non-writable, in Node as here.

## What fixed it

The three constructors got what Phase 173 gave `Headers`, `Response` and
`Request` and Phase 756 gave `WebSocket`: a per-realm interface prototype
object, rooted by the constructor's own `prototype` property and by
`set_payload_captured` (never by a `JsValue` inside the lambda — finding
792), with the instance's `[[Prototype]]` set from the payload at
construction. With no constructor left without a `prototype`, the hatch
itself could go: `js_ordinary_has_instance` throws for every function
whose `prototype` is not an object, script or native, and the primitive
left-hand side's own earlier return is what keeps `1 instanceof Math.max`
at `false` on both engines.

The three test262 tests the row still listed as open
(`AsyncFunctionPrototype-is-not-callable.js` and its relatives) were
already passing before this phase — 18/18, 23/23 and 23/23 of
`built-ins/AsyncFunction`, `built-ins/GeneratorFunction` and
`built-ins/AsyncGeneratorFunction` on the pinned corpus — the kind's
prototype objects existing since the `function_kind_prototype` work. The
residual was the Note's, and the Note's example needed correcting.

## Where it is asserted

[`tests/suites/1379-a-native-without-a-prototype-throws-in-instanceof.cpp`](../../tests/suites/1379-a-native-without-a-prototype-throws-in-instanceof.cpp)
holds the Node matrix and the host shapes;
`tests/test_suite.cpp`'s `js_a_function_is_the_prototype_of_a_function`
now expects `TypeError` for `[] instanceof Function.prototype`, with Node
v22.22.3 named in the comment where `false` used to be.
