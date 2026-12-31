# `document.all` was undefined, and `$262.IsHTMLDDA` with it

**Reading `document.all` yielded the value `undefined`, because the
property did not exist.** The HTML Standard's `document.all` is an
ordinary callable carrying the [[IsHTMLDDA]] slot: calling it
returns null, `typeof` it is "undefined", it is falsy, `==` equates
it only with null, undefined and itself, and neither `===` nor
`Object.is` equates it with undefined. None of that was possible
here: the runner's HOST_HOOKS documented `$262.IsHTMLDDA` as "a
host-defined object the engine does not have", so the 25 annexB
`emulates-undefined` files — String.prototype match/matchAll/
replace/replaceAll/search/split discovering their `@@method` on it,
Array.from and TypedArray.from calling it as `@@iterator`, defaults
and coalesce declining to treat it as undefined, iterator close
calling it and throwing on the null it returns, `class extends`
refusing it before reading `prototype` — all failed (annexB stood
at 35 failures of 1,086 at the pinned commit `2e58f87d8350`; the
graded set, which excludes annexB, stood at 15,669 of 15,686 and
stands there still).

Fixed in Phase 1725 by making the exotic object in the engine: a
native function flagged on its shared payload, calling to null,
non-constructible, with the three masquerades at the operations
that need them (`js_typeof`, `JsValue::is_truthy`,
`js_loose_equals`), one cached per document behind a new
`Document.prototype.all` getter; the runner now hands that same
object over as `$262.IsHTMLDDA`. annexB now stands at 10 failures
(finding 1725).
[phase](../phases/1725-document-all-is-the-html-dda-exotic-object.md),
[finding](../findings/1725-the-masquerades-live-at-the-operations.md).

## Files

- `include/litebird/js/JsValue.hpp`
- `src/js/JsOps.cpp`
- `src/js/JsValue.cpp`
- `src/js/DomDocumentBindings.cpp`
- `tests/suites/1725-document-all-is-the-html-dda-exotic-object.cpp`
- `tools/conformance/run_test262.py`
