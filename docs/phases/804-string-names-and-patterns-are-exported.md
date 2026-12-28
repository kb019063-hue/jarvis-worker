# String module names and binding patterns are exported names.

`export { v as "str name" }`, `import { "str name" as x } from`, and `export const { a, b: { c }, d = 1, ...rest } = obj` work in module workers now, with the invalid forms still refused — the static subset's deliberate refusals are gone, the grammar's refusals remain.

## The fix

`src/js/Worker.cpp`:

1. **`module_export_name_token` accepts a `String`.** A ModuleExportName may be a StringLiteral where the grammar puts one, and `JsLexer` already cooks string tokens to their decoded value, so the token's text is the property key as written. The widening is safe because every position where a string is *illegal* re-checks the token as a binding afterwards: the local side of an export clause without `from` ("local export bindings must be identifiers"), an import shorthand ("an imported binding must be an identifier"), and the default name in a default-plus-named import. `export * as "s" from` and `export { "s" } from` light up on the same widening.
2. **`collect_binding_pattern_exports` walks a binding pattern** and calls `module_add_export` for every name it binds — the same set the normal parser records in `lexical_decls` via `collect_names`, so the two walks agree (duplicate export names and pattern-bound TDZ behave identically). The walk skips property keys (`"key":`, `1:`, `[computed]:`), elisions, `=` defaults (depth-tracked; no top-level comma exists inside an AssignmentExpression), and recurses into nested patterns; `...rest` binds its target's name.
3. **Multi-declarator `export let a, b` needed no change** — the collector's comma already re-arms the binding position. It is pinned by the suite.

## Suite

`tests/suites/804-string-names-and-patterns-are-exported.cpp` runs twelve module-worker cases over an origin-root fixture: multi-declarator (`ma=2, mb=5` after mutation — live), object pattern with rename/nested/default/rest, array pattern with hole/default/rest, string export+import, namespace string keys (`ns["str name"]`, enumerable), bare string re-export, renamed string re-export, `export *` carrying string names (Node v22.22.3 does the same), `export * as "ns name" from`, and the three refusals — import shorthand with a string, export clause with a string and no `as`, duplicate export name — each asserting the `SyntaxError` message.

## Write-ups

`docs/findings/804-string-names-and-patterns-are-exported.md`, and the row in `docs/tasks/general-es-module-semantics-and-transferable-messaging.md`.

## Checks

`build/test_suite` 804/804 (the whole engine), `verify-bytecode` 798/798 agree and 48/48 refused (the widened token changes no stored bytecode), `dom-conformance` 678/678, `security-worker` 17/0, `js-conformance` 1154/1158 (the four pre-existing refusals), `check_suites`/`check_docs --base origin/main`/`check-numbers` clean, `native_capture_audit` clean, ASan on suite 804 after a push, and the 21-job lot via `tools/ci/check_pr.py merge 804`.
