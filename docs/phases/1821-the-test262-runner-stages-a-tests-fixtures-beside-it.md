# The test262 runner stages a test's fixtures beside it

**Phase 1821, finding 1821.** `run_one` in
`tools/conformance/run_test262.py` now stages a test whose
directory holds `*_FIXTURE.js` modules: the assembled script,
the blank page and copies of the directory's fixtures in one
temporary directory (`fixtures_beside`, listed once per
directory under a lock), so `./x_FIXTURE.js` resolves beside the
test the way test262-harness resolves it. A test with no
fixtures keeps Phase 1777's shared blank page and temporary
script file exactly as they were. The classification below the
spawn is untouched.

Measured at the pinned commit `2e58f87d8350`, same binary,
paired `--json` diffs: `language/expressions/dynamic-import`
(967 run) 530 pass → **761 pass**, 230 gained, none lost;
`language` whole 22,413/23,015 → **22,643**, 231 gained in all
(the 230 plus `module-code/top-level-await/dynamic-import-of-waiting-module.js`),
one false pass unmasked (below), net +230; `built-ins` identical
at 18,867/23,866 with zero flips (its only fixture directory,
`ShadowRealm/prototype/importValue`, fails on the absent
`ShadowRealm` either way); `annexB` 1,083/1,086, untouched (no
fixture directories there). The whole suite reads
**42,363 → 42,593** of 47,967; `docs/metrics.json`'s
`test262_whole_suite` is re-measured and `make metrics`
propagates it.

The 206 dynamic-import failures that remain are no longer
fetch failures: 148 are the `import.defer`/`import source`
proposals the parser does not parse, and 58 are engine shapes
the staging unmasked — instantiation-error rejections
(`catch/instn-iee-err-*`, where `ResolveExport` failures must
reject with a `SyntaxError` and the run ends in an uncaught
`TypeError: Cannot convert object to primitive value`), the
module-namespace exotic (`namespace/await-ns-*` and
`promise-then-ns-*`, where namespace properties read `undefined`
after `await`/`then`), and import attributes
(`import-attributes/2nd-param-*`). They are rowed in
[1821's follow-up task](../tasks/1821-dynamic-import-shapes-the-staging-unmasked.md);
the proposals are a feature of their own. One former pass
belongs to the same unmasking:
`module-code/source-phase-import/import-source.js` had passed
because the fetch refusal was the non-`SyntaxError` rejection
it asks for; staged, its fixtures reach the engine and the
rejection is the parse `SyntaxError` for `import source`, so
it fails honestly until source-phase imports land.
