# Phase 819 — Import attributes and JSON modules

Row 19 of the open-tasks table held one bullet: *import attributes (`{ with: ... }`)*.
Static `import`/`export … from` refused any clause after the specifier, dynamic
`import()` refused a second argument outright (`SyntaxError: import() takes one
argument`), and a `.json` file could never be a module because nothing could
tell the fetch it was one. This phase implements the whole bullet against
Node v22.22.3: the grammar in both positions, the attribute pairs carried to
the module fetch for MIME selection, and `type: "json"` modules whose `default`
export is the parsed value. The transformer is shared by module workers and
document module scripts (`ScriptModuleGraph` wraps `ModuleGraphEngine`), so one
change serves both.

## The fix

1. **Grammar (`include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`)** —
   `ImportCallExpr` gained an `options` member; `parse` of `import()` now takes
   an optional second argument (an expression evaluated at run time — whether
   it is an object with a string-valued `with` is a runtime TypeError, not a
   parse error) and a trailing comma on either argument list
   (`import(x,)`, `import(x, {})`, — both legal in Node and pinned by
   test262's `dynamic-import/import-attributes/syntax/valid/*`). Spread in the
   argument list stays refused.

2. **The static `with` clause (`src/js/Worker.cpp`)** — a new
   `parse_module_attribute_clause` runs after `module_statement_end` in both
   `parse_module_import` (specifier, default, and named forms) and
   `parse_module_export`'s `from` and star branches. It accepts `with` as an
   IdentifierName (not `module_contextual`, so `import x from y with` cannot be
   a variable named `with`), keys that are IdentifierNames or strings, string
   values only, a trailing comma, and an empty clause; duplicate keys are a
   SyntaxError. The check sits **before** the newline-ASI rule in
   `module_statement_end`, so `import { jsval } from './b.js'\nwith {};` parses
   (Node does too). `ModuleDependency` now carries the pairs in source order.

3. **Transport (`include/litebird/js/JsOps.hpp`, `include/litebird/js/JsInterpreter.hpp`,
   `include/litebird/js/Worker.hpp`, `src/js/JsEval.cpp`)** —
   `litebird::ImportAttributes` (`std::vector<std::pair<std::string,std::string>>`)
   lives in `JsOps.hpp` because `Worker.hpp` only forward-declares
   `JsInterpreter`; `DynamicImportHandler` and
   `ScriptModuleGraph::import_resolved` take it through to the engine.
   `eval_import_call` evaluates the options bag with Node's exact rejections
   as *promise* failures, never sync throws: non-object → `The second argument
   to import() must be an object`, non-object `with` → `The 'assert' option
   must be an object`, non-string value → `Import assertion value must be a
   string`; unknown option keys are ignored and `with`'s own keys are
   enumerated in order.

4. **Fetch, MIME, and JSON modules (`src/js/Worker.cpp`)** —
   `load_worker_script` gained a `ModuleScriptKind` (JavaScript /
   ModuleDefault / ModuleJson) and reports the response Content-Type.
   `discover_external` validates in Node's order *after* the fetch —
   unsupported key, unsupported `type` value, `is not of type "json"`,
   `needs an import attribute of "type: json"` — and records the failure as a
   `ParseFailed` entry with a TypeError `error_value`, so both static graphs
   and dynamic imports surface the same message. A `type: "json"` record is
   validated with `Json::parse` (SyntaxError naming the module on bad content)
   and rewritten to `export default JSON.parse(<quoted source>);` — parsing
   twice keeps `__proto__` an own key and the prototype chain untouched, which
   an object-literal embed would not.

5. **Dynamic wiring (`src/js/Worker.cpp`, `src/js/DomWindowBindings.cpp`)** —
   the worker and document `import()` handler lambdas take the attributes and
   capture them **by value** into the posted job (the handler's parameter is
   dead by the time the job runs).

## Suite

`tests/suites/819-import-attributes-shape-and-json-modules.cpp` runs
twenty-five module-worker cases over an origin-root fixture set (`.json`,
`.js`, a broken `.json`, a re-export chain, and a `__proto__` payload): the
valid shapes (default, namespace, trailing comma, string key, empty clause,
newline-before-`with`, re-export, dynamic options, unknown option keys
ignored, static/dynamic identity), the `__proto__` own-key pin, the four
load-time TypeErrors in Node's order, the three parse-time SyntaxErrors, the
bad-JSON SyntaxError, and the four dynamic-only rejections — every line
differential-tested against Node v22.22.3 first.

## Write-ups

`docs/findings/819-a-url-with-two-attribute-sets-is-one-module.md`, and the row
in `docs/tasks/general-es-module-semantics-and-transferable-messaging.md`.

## Checks

`build/test_suite` 819/819 (the whole engine, after merging main), test262
`built-ins language annexB` **+23 pass / 0 regressions** against a baseline
rebuilt from the merged base (37935 → 37958; all 23 in
`language/expressions/dynamic-import/import-attributes/`), `verify-bytecode`
48/48 refused and 0 agreement failures, `security-worker` 17/0,
`js-conformance` 1154/1158 (the four pre-existing refusals) with the everyday
probe 90/90, `check_suites`/`check_docs --base origin/main`/`check-numbers`
clean, `native_capture_audit` clean (230 files), ASan on suite 819 after a
push, and the 21-job lot via `tools/ci/check_pr.py merge 819`.
