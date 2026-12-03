# Phase 695 — clone refusals quote function source descriptions

Task: [A clone refusal quotes the engine's description of a function where
Node's quotes V8's](../tasks/670-a-clone-refusal-quotes-the-engine-s-description-of-a-function.md).
Finding 695.

## 1. What was wrong

`structuredClone(function () {})` rejected the value as `a function could not
be cloned.` The structured-clone writer used by `MessagePort.postMessage` and
`Window.postMessage` said `A function could not be cloned.` Node v22.22.3
instead includes the function's V8-style source description, such as
`function () {} could not be cloned.` The engine already retains
script-function source on the parsed node; `Function.prototype.toString` is a
separate surface and must not be changed to fix clone errors.

## 2. What changed

The direct clone path in `BuiltinsObject.cpp` and the shared
`StructuredCloneWriter` in `JsOps.cpp` now use `JsValue::to_string()` for
function refusals. For parsed script functions and classes this returns the
retained source range; native functions use the existing native-function
representation. The writer's packet errors flow unchanged through
MessagePort, Window, and worker clone paths. Other unsupported-value wording
and `Function.prototype.toString` are unchanged.

The new Phase 695 suite compares exact `DataCloneError` messages from
`structuredClone`, `MessagePort.postMessage`, and `Window.postMessage` for
anonymous and named functions, a class, an arrow, an async function, a
`Function`-constructed function, and `Math.max`. The Phase 605 writer test now
expects the function source description rather than the old generic wording.

## 3. Result

All three sinks use the same source-derived description and preserve the
existing `DataCloneError` name and suffix. The transfer-list and other
unsupported-value errors are unaffected.

## 4. How it was verified

- `python3 tools/ci/one_suite.py ./build/test_suite
  tests/suites/695-structured-clone-function-description.cpp`: **1 suite
  passed**, checking **24** exact sink/message combinations. Node.js
  **v22.22.3** supplied the expected strings, including native and
  dynamically constructed functions.
- The related clone suites 252, 414, 605, 670, and 691 each passed alone after
  the update. `make -j2 all && make -j2 test` passed all **722** engine suites
  and **114 / 114** cross-origin checks.
- `make conformance && make js-conformance && make dom-conformance && make
  url-conformance && make xml-conformance`: HTML tree construction
  **1,973 / 1,973**; JavaScript **1,153 / 1,158** (99.6%, everyday probe
  **90 / 90**); DOM **678 / 678** (everyday probe **68 / 68**); URL
  **1,188 / 1,188**; W3C XML **1,718 / 1,718** across **2,585** documents,
  with no crashes or timeouts.
- `make wpt`: **9,570 / 9,824** subtests across **190** files; the **254**
  failures were in `grid-resolved-tracks` (183),
  `intrinsic-auto-repeat-lanes` (64), serializer tests (6 total), and
  `test-checks-parent-global` (1).
- `make diff-trees`: four seeded comparisons of **1,500** pages each had zero
  differences against corrected parse5 8.1.1. `make diff-xml` (with lxml
  6.2.1): **3,958 / 4,000** documents agreed with both Expat and libxml2; the
  **13** disagreements were between those references, all **29** out-of-grammar
  version numbers were refused, and all **3,000** XML round trips matched.
- `make fuzz`: page mutations **400**, pipeline runs **400**, XML mutations
  **600**, media cases **2,400**, CSS Color inputs **5,009**, and Brotli
  mutation inputs **2,000** completed with **0 findings or crashes**; the
  Brotli valid, bomb-cap, and invalid-input checks also passed.

## 5. What is still open

No remaining gap in the task's tested function-description cases is known.
`Function.prototype.toString` intentionally retains its existing formatting.
