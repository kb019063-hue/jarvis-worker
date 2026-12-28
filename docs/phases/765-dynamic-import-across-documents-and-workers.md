# Phase 765 — dynamic `import(specifier)` across Documents and Workers

Task: row 8 (`docs/tasks/general-es-module-semantics-and-transferable-messaging.md`) and `ROADMAP.md` Tier 1 row 6 / Wave 2 row 9 / Wave 4 row 26. Finding 765 (`docs/findings/765-dynamic-import-stub-and-script-or-module-referrer.md`).

Modern web bundles (Vite, Rollup, webpack, esbuild, Next.js, SvelteKit, Astro, Lit, Three.js) rely on dynamic `import(specifier)` for lazy route chunks, feature-detected polyfills, locale packs, and worker plugins. Prior to this phase:

- `eval_import_call` (`src/js/JsEval.cpp`) was an unconditional stub from Phase 224 that coerced its specifier with `ToString`, rejected options objects containing `with`, and immediately returned a `Promise` rejected with `TypeError: dynamic import is not available`.
- `ModuleGraphEngine::transform_module_source` (`src/js/Worker.cpp`) scanned top-level `import` tokens and explicitly threw `SyntaxError: dynamic import() is not supported in module workers yet` whenever `import(` appeared at module top level.
- `JsInterpreter` and `FunctionData` had no `[[ScriptOrModule]]` referrer tracking (`GetActiveScriptOrModule()` in ECMA-262 §9.4.2 / HTML §8.1.6.5 `HostLoadImportedModule`), so functions defined in external classic scripts, `defer` scripts, `<script type="module">`, `importScripts(...)`, `eval`, `new Function`, or suspended `async`/generator frames could not resolve relative specifiers or inherit CORS credentials from their originating script or module.
- `ModuleGraphEngine::discover_external` stripped URL `#fragment` components via `strip_url_fragment` (`ResourceLoader::fetch` strips fragments over the wire), collapsing `import("./m.js#a")` and `import("./m.js#b")` onto the same module-map key instead of preserving full URLs per HTML §8.1.6.2 / Fetch §4.4 step 12.

## What changed

- **ECMA-262 `GetActiveScriptOrModule()` & function/generator referrer preservation (`include/litebird/js/JsValue.hpp`, `include/litebird/js/JsInterpreter.hpp`, `src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/Worker.cpp`):**
  - Added `JsValue::ScriptOrModuleRecord` (`has_script`, `base_url`, `include_credentials`, `omit_credentials`) on `FunctionData` (`OrdinaryFunctionCreate` step 6: `F.[[ScriptOrModule]] = GetActiveScriptOrModule()`), `JsInterpreter::ScriptOrModuleScope` (RAII stack), and `JsInterpreter::active_script_or_module()`.
  - Captured `active_script_or_module()` in `JsInterpreter::make_function` — covering ordinary functions, arrows, methods, class constructors, `eval` / `(0, eval)`, and `Function` / `AsyncFunction` / `GeneratorFunction` / `AsyncGeneratorFunction` — and pushed `ScriptOrModuleScope` across `invoke_function`, `call_legacy_function`, and suspended/resumed `async` & generator `GeneratorData` frames (cleaned up on generator completion and `~JsInterpreter()`).
  - Pushed `ScriptOrModuleScope` at every script and module execution entry point:
    - Parser-run external, inline, and `defer` classic `<script>`s in `JsInterpreter::load_page` and `JsInterpreter::load_xml_page` (external scripts use response `loaded_url`; inline scripts snapshot `doc->base_url()` and `crossorigin` at prepare time).
    - Dynamically inserted external and inline classic `<script>`s in `dom::run_inserted_script`.
    - Static and dynamic ES module instantiation/evaluation in `ModuleGraphEngine::instantiate_record` (with `record->url` and inherited module credentials).
    - Classic `Worker` root script execution and nested `importScripts(...)` calls in `WorkerObject::worker_thread_main`.
  - When `GetActiveScriptOrModule()` is empty (e.g. a `setTimeout("import('./x.js')", 0)` string handler or bare `eval` with no enclosing script frame), resolution falls back to the current `Document::base_url()` (honoring live `<base href>`) or `WorkerGlobalScope` script URL with `"same-origin"` credentials per HTML `HostLoadImportedModule`.

- **`eval_import_call` & host dynamic-import hooks (`include/litebird/js/JsInterpreter.hpp`, `src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/Worker.cpp`):**
  - Preserved ECMA-262 §13.3.10 evaluation order in `eval_import_call`: evaluate specifier (propagating abrupt completions), validate second-argument options object (`TypeError` if non-`undefined` non-object or if `options.with` is non-`undefined`, wrapping abrupt getter completions into a rejected `Promise`), coerce specifier via `ToString` (wrapping `Symbol` / broken `toString()` `TypeError`s into a rejected `Promise`), and delegate to `m_dynamic_import_handler(specifier, options, active_script_or_module())`. Bare `JsInterpreter(nullptr)` without a host realm still rejects cleanly with `TypeError`.
  - Wired `Window` document realms in `dom::reset_module_graph` (`DomWindowBindings.cpp`):
    - Resolves `specifier` via `resolve_module_specifier_url` against `referrer.base_url` (or `doc->base_url()`), rejecting unresolvable/bare specifiers asynchronously with `TypeError`.
    - Builds a `RequestContext` with `RequestMode::Cors` and referrer credentials (`"include"` when `crossorigin="use-credentials"`, `"same-origin"` when missing or `crossorigin="anonymous"` — matching HTML's unified module-script credentials table across both classic and module referrers).
    - Schedules cached module records (`ScriptModuleGraph::is_cached_record`) onto the microtask queue (`EventLoop::post_microtask`) so already-loaded modules settle before `setTimeout(..., 0)` macrotasks, and schedules uncached fetches via `EventLoop::post_task`, relying on `Promise.cpp`'s weak `PendingRegistry` so reactions on unreferenced `import('./x.js').then(...)` Promises survive GC stress while never pinning dead realms on un-drained event loops.
    - Guards realm liveness (`find_realm(realm_id)` + `weak_doc.lock()` + `part.module_graph === expected_graph`) so detached `<iframe>`s or navigated documents never touch stale realms, restores `JsIntrinsics` for the target realm before resolving/rejecting, and temporarily sets `document.currentScript` to `null` during module evaluation.
    - Note on `Promise::resolve`: resolving a Promise with a module namespace exotic object naturally assimilates an exported `then` function (`export function then(resolve) { ... }`) per ECMA-262 §27.2.1.3.2.
  - Wired both **classic** and **module** `Worker`s in `WorkerObject::worker_thread_main` (`Worker.cpp`):
    - Every `Worker` now owns a GC-rooted `std::shared_ptr<ScriptModuleGraph>` (`worker_modules`), shared between static root evaluation (for `{ type: "module" }`) and dynamic `import()` (for both classic and module Workers), guarded by a `WorkerAliveGuard` on shutdown.

- **MessageEvent no longer roots a page realm through an uncounted handle (`src/js/Worker.cpp`):** `attach_event_methods` captured `JsValue ev_ref = event` by value inside the `preventDefault` native-function lambda. A `JsValue` held only inside a `std::function` is a handle the collector cannot count, so every worker-delivered `MessageEvent` had `handle_count != gc_seen` and was marked as a root for ever — taking the worker instance, the page's `onmessage` closure, the global environment, and the whole page realm with it (the ~629 agent-0 cells that failed `test_automatic_gc_reclaims_churn_without_calling_gc`). The lambda now reads the event from `JsValue::current_captured()[0]` with `set_payload_captured({event})`, the sanctioned way to carry a `JsValue` across a native callback, so the event is collected with its realm.

- **Shared `ScriptModuleGraph::import_resolved`, `#fragment` / `?query` module-map keys, and dynamic fetch-retry semantics (`include/litebird/js/Worker.hpp`, `src/js/Worker.cpp`):**
  - Permitted `import(` at module top level in `ModuleGraphEngine::transform_module_source` while continuing to enforce static `import` declaration syntax.
  - Preserved `#fragment` suffixes from `requested_url` onto `loaded_url` in `ModuleGraphEngine::discover_external` (Fetch §4.4 step 12), and removed `strip_url_fragment` canonicalization in `resolve_module_specifier_url` / `import_resolved` / `evaluate_entry_url` so distinct `?query` and `#fragment` URLs (`./m.js`, `./m.js#a`, `./m.js#b`, `./m.js?v=1`) create distinct module records with matching `import.meta.url` while identical URLs share a single live namespace (`ns1 === ns2 === staticNs`).
  - Added `ScriptModuleGraph::import_resolved`: returns cached `Evaluated` namespaces or rethrows identical cached `[[ParseError]]`/`[[EvaluationError]]` objects (`dErr === staticErr`, never firing `window`/`self` `error`), while clearing transient `m_failed_fetches` entries for uncached URLs so network/404/MIME failures on dynamic `import()` retry on subsequent `import()` calls (whereas static `<script type="module">` retains single-attempt `m_failed_fetches` caching).

## Measured

| Scenario | Before Phase 765 | After Phase 765 |
| :--- | :--- | :--- |
| `import("./mod.js")` in classic `<script>` / event handler | Rejected with `TypeError: dynamic import is not available` | Resolves relative to active classic `<script src>` (or `<base href>` for inline / timer string), fetches via CORS, links & evaluates once, resolves `Promise` to live `[object Module]` namespace |
| Top-level `import("./mod.js")` inside `<script type="module">` or module `Worker` | Threw `SyntaxError: dynamic import() is not supported in module workers yet` | Parses and resolves relative to enclosing module's response URL; shares module map (`ns === staticNs`) and live bindings |
| `import("./mod.js")` inside `eval`, `(0, eval)`, `new Function`, or across `await` / `yield` | Rejected stub; no `[[ScriptOrModule]]` slot on functions or generators | Preserves creator script/module referrer across closures, dynamic functions, and suspended async/generator resumptions |
| `import("./mod.js")` inside classic `Worker` and `importScripts("/sub/helper.js")` | Rejected stub; classic `Worker` had no `ScriptModuleGraph` | Classic and module `Worker`s both own a GC-rooted `ScriptModuleGraph`; `importScripts` pushes helper script URL onto `ScriptOrModule` stack |
| `import("./m.js#a")` vs `import("./m.js#b")` vs `import("./m.js?v=1")` | `strip_url_fragment` collapsed `#a` and `#b` onto one record and stripped `#a` from `import.meta.url` | Distinct module-map entries and `import.meta.url` values per full resolved URL |
| Error caching vs transient network failure on `import()` | Always rejected with stub `TypeError` | `SyntaxError` and runtime throws cache in module map (`dErr === staticErr`, 1 fetch, 0 `window` `error` events); network/404/MIME failures reject with `TypeError` without poisoning later `import()` retries |

### Differential cross-check against Headless Chromium 158.0.0

Ran an end-to-end two-origin live HTTP differential harness (`build/litebird --virtual-time-budget=60000` vs Headless Chromium `158.0.0` with web security enabled) serving the identical multi-origin application:

- **27 / 27** JSON properties matched **byte-for-byte** (`Exact match: true`):
  - Referrer resolution across external classic `<script>`, direct `eval`, indirect `(0, eval)`, `new Function`, multi-`await` `async` function, `<script type="module">`, and inline `<script>` under `<base href="/base-dir/">`.
  - Shared static/dynamic namespace identity (`sPlain === window.staticShared`), live binding mutation (`liveCount === 2`), `#fragment` and `?query` distinctness + `import.meta.url` fragment preservation, and exotic `[object Module]` invariants (`null` prototype, non-extensible, sorted keys).
  - Bare-specifier fresh `TypeError`s (`eBare1 !== eBare2`), cross-origin no-CORS `TypeError`, cached `SyntaxError` & `RangeError` identity shared with static `<script type="module">` (`synCached === true`, `thrCached === true`), transient 404 retry (`["TypeError", "ok-retry"]`), 4-way wildcard CORS credential matrix across classic/module × default/`use-credentials` (`["ok", "TypeError", "ok", "TypeError"]`), `0` `window` `error` events during dynamic imports, `<iframe>` module-map isolation, classic `Worker` + `importScripts` referrer resolution, and module `Worker` static+dynamic namespace sharing.

## Verification

- `make -j4 suite SUITE=tests/suites/765-dynamic-import-across-documents-and-workers.cpp`: **PASSED** (referrer resolution across classic/defer/inline/`<base href>`/`eval`/`(0, eval)`/`new Function`/`async`/generators/`currentScript === null`, module-map sharing + `#fragment`/`?query` + microtask vs `setTimeout` ordering + live bindings + cyclic graphs + `export function then` assimilation + GC stress, error semantics + 404 retry + cached `SyntaxError`/`EvaluationError` + 6-way two-origin CORS credentials/cookie matrix, and XHTML + `<iframe>` isolation/detach safety + classic & module `Worker`s).
- `python3 tools/ci/one_suite.py build/test_suite` across `import_calls_parse_and_reject_without_a_loader` and suites `559`, `575`, `583`, `624`, `750`, `765`: **7 / 7 PASSED**.
- Full `./build/test_suite` after the `attach_event_methods` fix and the `origin/main` merge: **all 789 suites passed**, including `test_automatic_gc_reclaims_churn_without_calling_gc`.
- `python3 tools/ci/check_suites.py`: exit `0`.
- Post-push sanitizer check (`AGENTS.md`): `make -j2 asan-suite SUITE=tests/suites/765-dynamic-import-across-documents-and-workers.cpp`.

## Still open (honest boundaries)

- **`<script type="importmap">`** (`HTMLScriptElement.supports("importmap")` remains `false` so pages do not assume import-map bare-specifier resolution works).
- **Top-level `await`** in async ES module graphs.
- **Import attributes** (`import("./data.json", { with: { type: "json" } })` continues to reject with `TypeError` until JSON/CSS module scripts are supported).
