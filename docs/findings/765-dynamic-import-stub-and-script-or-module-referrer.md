# Finding 765 — `import()` was a rejected stub, modules forbade `import(` at top level, and functions carried no `[[ScriptOrModule]]` referrer

**Severity:** high web-compatibility blocker for modern code-split bundles. Any page, module, or Worker calling `import(specifier)` received an immediate rejected `Promise` (`TypeError: dynamic import is not available`), any ES module containing `import(` at top level failed to parse with `SyntaxError: dynamic import() is not supported in module workers yet`, and functions lacked ECMA-262's `[[ScriptOrModule]]` slot needed to resolve relative specifiers or inherit CORS credentials when invoked asynchronously.

**Found by:** auditing the remaining ES-module gaps in `docs/tasks/general-es-module-semantics-and-transferable-messaging.md` (row 8) after Phase 750 landed static `<script type="module">`, and running a 27-point multi-origin differential probe against Headless Chromium `158.0.0`.

## Four distinct defects uncovered

1. **`eval_import_call` had no host hook and rejected unconditionally (`src/js/JsEval.cpp`).** Phase 224 wired `ImportCall` grammar parsing, specifier `ToString` coercion, and `options.with` validation, then unconditionally rejected the returned `Promise` with `TypeError("dynamic import is not available")`.
2. **`ModuleGraphEngine::transform_module_source` rejected top-level `import(` as a static-import syntax error (`src/js/Worker.cpp`).** When scanning top-level tokens for `import` declarations, the module source transformer explicitly checked for `(` after `import` and threw `SyntaxError("dynamic import() is not supported in module workers yet")` instead of letting expression statements like `import("./lazy.js").then(...)` pass through to the JS parser.
3. **No `[[ScriptOrModule]]` record on functions, generators, classic scripts, or `importScripts` (`include/litebird/js/JsValue.hpp`, `src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/Worker.cpp`).** Per ECMA-262 §10.2.3 step 6 (`OrdinaryFunctionCreate`) and HTML §8.1.6.5 (`HostLoadImportedModule`), every JS function — including functions created inside `eval`, indirect `(0, eval)`, `new Function`, and `importScripts(...)` — records `GetActiveScriptOrModule()` at creation time and restores it when called or resumed across `await`/`yield`. Without that stack and slot, an exported helper in `/assets/app.js` called from a click listener on `/pages/index.html` would resolve `import("./chunk.js")` against `/pages/chunk.js` instead of `/assets/chunk.js`, and would lose `<script crossorigin="use-credentials">`.
4. **`ModuleGraphEngine` stripped URL `#fragment` suffixes (`src/js/Worker.cpp`).** `ResourceLoader::fetch` strips `#fragment` over HTTP (so `FetchResponse::loaded_url` never contains `#...`), and `ModuleGraphEngine` called `strip_url_fragment` before keying `m_records`. Differential testing against Headless Chromium `158.0.0` confirmed that HTML's module map and `import.meta.url` preserve the full resolved URL including `#fragment` (`import("./m.js#a") !== import("./m.js#b")` and `import.meta.url.endsWith("#a")`), per Fetch §4.4 step 12 (re-attaching the request URL fragment when the response URL has none).

## Why it survived

- **Phase 224 intentionally stopped at parser + test262 negative-case shapes.** At the time `ImportCall` landed, module graphs were private to `Worker.cpp` and `Window` documents had no module map at all.
- **Static module tests never used `#fragment` specifiers or cross-turn referrer callbacks.** Suites `559`, `575`, `583`, `624`, and `750` tested static `import` declarations resolved synchronously against `record->url` without `#fragment` suffixes or asynchronous function callbacks.

## Origin

Checked with `git log -S` and `git log --oneline`:

- Commit `4ac106106` (*"js: import() parses as an Import Call and answers a rejected promise (Phase 224, finding 228)"*): added `ImportCall` parsing and the stub `eval_import_call` in `src/js/JsEval.cpp`.
- Commit `9c3fce145` (*"Implement module workers and structured clone"*): introduced `strip_url_fragment` on module URLs and the top-level `import(` `SyntaxError` guard in `src/js/Worker.cpp` (updated in commit `f55b22a59`, *"Add import.meta to module workers"*).

## Lesson

Dynamic `import()` is not merely an async wrapper around `evaluate_entry_url`: its observable behavior depends on ECMA-262's `GetActiveScriptOrModule()` referrer stack surviving function creation (`eval` and `new Function` included) and `async`/generator suspension, on Fetch §4.4 preserving `#fragment` suffixes on `loaded_url` for module-map keys and `import.meta.url`, and on distinguishing cached module records (`[[ParseError]]` / `[[EvaluationError]]`) from uncached network failures that a later `import()` must retry.
