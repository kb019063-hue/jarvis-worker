# Dynamic-import shapes the fixture staging unmasked

**Found by Phase 1821** ([phase](../phases/1821-the-test262-runner-stages-a-tests-fixtures-beside-it.md),
[finding](../findings/1821-a-fetch-failure-is-also-a-scoreboard-lie.md)),
which staged each test's `*_FIXTURE.js` beside it in
`tools/conformance/run_test262.py`. 230 tests in
`language/expressions/dynamic-import` stopped failing on the
fetch; the 58 that still fail (outside the
`import.defer`/`import source` proposals' 148) are three engine
shapes, measured on the pinned suite (2e58f87d8350) the same
day:

1. **Instantiation-error rejections** (`catch/instn-iee-err-*`,
   ~24 tests). IndirectExportEntries validation — a circular
   or ambiguous `ResolveExport` during instantiation — must
   reject the `import()` promise with a `SyntaxError`
   (`error.name === 'SyntaxError'`). The engine instead ends
   the run with `Uncaught (in promise) TypeError: Cannot
   convert object to primitive value`: the rejection reason
   (or its handling in the `.catch` chain) is not the
   `SyntaxError` the spec throws (§16.2.1.5 step 9, §15.2.1.16.3).
   Fixtures: `instn-iee-err-circular-{1,2}_FIXTURE.js`,
   `instn-iee-err-ambiguous*_FIXTURE.js` in `catch/`.
2. **The namespace exotic after `await`/`then`**
   (`namespace/await-ns-*`, `namespace/promise-then-ns-*`, 8
   tests). Properties of a module namespace read `undefined`
   where the module's values belong: the `default` descriptor's
   value is `undefined`, not `42`; a nested namespace
   (`productionNS2`) is `undefined` and not writable;
   `Reflect.defineProperty(ns, …)` answers `false` where the
   test's indirect call must answer `true`.
3. **Import attributes on the second argument**
   (`import-attributes/2nd-param-*`, 7 tests). Two still fail
   on the fetch *inside* the staged directory
   (`2nd-param-with-enumeration-enumerable`, `…-with-type-text`:
   the fetch with the options argument refuses a module the
   unstaged form fetches), and the rest assert the attributes
   validation this engine does not do (trailing commas,
   enumeration abrupts, `type` values).

**Still open:** all three. The `import.defer` and
`import source` proposal tests (148, in `catch/` and
`import-defer/`) are a parser feature of their own and not
this row; `module-code/source-phase-import/import-source.js`
fails honestly on the same missing feature.

## Files

`src/js/DomWindowBindings.cpp` (`HostImportModuleDynamically`
for documents: fetch, instantiation, the rejection),
`src/js/Worker.cpp` (the same for workers),
`src/js/JsEval.cpp` (module instantiation and the namespace
exotic object)

## Described in

ECMA-262 §15.2 (ImportCall), §16.2.1.5 (instantiate),
§16.2.1.16.2–3 (ResolveExport), §10.4.6 (module namespace
exotic); pinned test262
`language/expressions/dynamic-import/{catch,namespace,import-attributes}`
at 2e58f87d8350; Phase 1821 above.

## Note

Phase and finding are the taking pull request's number.
Measure against the staged runner (any run since Phase 1821):
the fetch is no longer available as an explanation in this
directory.
