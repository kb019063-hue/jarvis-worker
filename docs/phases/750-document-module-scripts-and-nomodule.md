# Phase 750 — document `<script type="module">` and `<script nomodule>`

Task: row 8 (`docs/tasks/general-es-module-semantics-and-transferable-messaging.md`) and `ROADMAP.md` Tier 1 row 6 / Wave 2 row 9 / Wave 4 row 26. Finding 750 (`docs/findings/750-document-module-scripts-and-nomodule.md`).

Modern web pages ship `<script type="module">` entrypoints (Vite, Rollup, esbuild, SvelteKit, Astro, native ESM) alongside `<script nomodule>` legacy bundles. Prior to this phase:

- `HTMLScriptElement.supports("module")` already answered `true`, yet `JsInterpreter::load_page`, `JsInterpreter::load_xml_page`, `iframe` loads, and `dom::run_inserted_script` only checked `is_classic_script` — silently ignoring every `<script type="module">` and executing `<script nomodule>` fallback scripts.
- Static ES-module graph fetching, transformation, linking, and cyclic evaluation existed only inside `Worker.cpp` for `new Worker(url, { type: "module" })`, with five latent bugs exposed once modules ran against `Window` documents (Finding 750).

## What changed

- **Shared `ScriptModuleGraph` & `ModuleGraphEngine` (`include/litebird/js/Worker.hpp`, `src/js/Worker.cpp`):**
  - Extracted the static ES-module graph engine from `Worker.cpp`'s anonymous namespace so both `Window` documents (`WindowPart::module_graph`) and module `Worker`s share one module-map, transformation, cyclic linking, and evaluation implementation.
  - Per-realm module map keyed by canonicalized URL (`strip_url_fragment`), cleared on document navigation (`JsInterpreter::init_builtins`) and GC-traced from `WindowPart::module_graph->mark_gc_roots()` so cached module namespaces, `import.meta` objects, live-binding getters, and cached `[[ParseError]]`/`[[EvaluationError]]` values survive garbage collection across script turns.
  - Migrated all four module namespace and import-environment native getters from `std::function` `JsValue` captures to `js_make_method` + `set_payload_captured` (`Extra::captured` / `JsValue::current_captured()`), eliminating the invisible `CellRef` `handle_count` pin so dead cyclic module documents and module Workers are reclaimed cleanly by GC.
  - Fixed `ObjectClass::ModuleImportEnvironment` to set `prototype = nullptr` so `Object.prototype` properties (`toString`, `valueOf`, `hasOwnProperty`) never shadow globals inside module scope.
  - Replaced temporary `__litebird_mod_*` properties on `global_env()` during `instantiate_record` with direct `JsFunction::call(interp, {}, JsValue::undefined())` invocation of the module factory taking `(exports, meta)` arguments — zero global-object pollution.
  - Fixed `export default function [name]() {}` and `export default class [Name] {}` transformation so named declarations remain hoisted/in-scope inside their own module (`export default function f() {} f()`) and anonymous declarations bind `__litebird_default_export` without fragile expression-statement semicolon hazards.
  - Enforced module early-error validation by parsing the transformed module body inside an async-disallowed function wrapper before linking (catching top-level `return`, `import` + `let`/`const`/`var`/`function`/`class` redeclarations, duplicate lexical bindings, and syntax errors up front with `SyntaxError`) and rejecting duplicate exported names (`export { a as x, b as x }`).
  - Implemented HTML / ECMA-262 error & fetch caching in `ScriptModuleGraph`:
    - Network, HTTP status, CORS, and strict JavaScript MIME failures (`is_javascript_mime_type` + `data:` MIME check) cache a `FetchFailed` entry so subsequent `<script type="module">` or `import` edges to the same URL fail immediately without re-fetching, firing `"error"` on the `<script>` element and nothing on `window`.
    - Bare/unresolvable specifiers (`TypeError`), parse/instantiation errors (`SyntaxError`), and runtime evaluation throws cache the exact JS error object (`[[ParseError]]` / `[[EvaluationError]]`) so subsequent imports rethrow the identical object (`e1 === e2`), firing `"load"` on external `<script src>` (nothing on inline) and reporting an `ErrorEvent` on `window`.
  - Decoded fetched module script bodies strictly as UTF-8 (`utf8_decode`, honoring HTTP `Content-Type` `charset=` only and ignoring `<script charset>` and document `windows-1252` fallback per HTML §4.12.1.1 / Fetch).
  - Aligned module namespace exotic objects with ECMA-262 §10.4.6 (`prototype = nullptr`, sorted `export_names`, non-writable/non-enumerable/non-configurable `Symbol.toStringTag = "Module"`, `extensible = false`).

- **HTML `<script>` classification, `nomodule`, CORS credentials, defer/async/dynamic ordering, XML/XHTML, and `<iframe>` (`include/litebird/js/DomBindings.hpp`, `src/js/DomWindowBindings.cpp`, `src/js/JsInterpreter.cpp`):**
  - Added `dom::classify_script_element`:
    - Exact ASCII case-insensitive `"module"` (`ascii_lower(*type) == "module"`, *without* trimming whitespace, matching HTML §4.12.1.1 and Blink: `type="MODULE"` is a module script; `type=" module "` is an ignored data block; `language="module"` does not make a module script).
    - Classic scripts skip execution (and network fetch!) whenever `nomodule` boolean attribute is present (`has_attribute("nomodule")`), while `<script type="module" nomodule>` ignores `nomodule` and executes normally.
  - Added `dom::make_module_request_context`: module fetches always use `RequestMode::Cors`, with credentials mode `"include"` only when `crossorigin` is ASCII case-insensitively `"use-credentials"` and `"same-origin"` otherwise (both missing `crossorigin` and `crossorigin="anonymous"` send cookies same-origin and omit them cross-origin). Descendant static `import` fetches inherit the root `<script>`'s credentials mode and resolve relative specifiers against the importing module's response URL (after redirects), while inline module scripts resolve relative specifiers against the document `<base href>` / document URL at prepare time.
  - Wired parser-inserted module scripts in `JsInterpreter::load_page`:
    - Default `<script type="module">` (inline and external `src`) queues in the deferred list alongside `<script defer src="...">` in exact document FIFO order, runs after parsing finishes with `document.currentScript === null` and `this === undefined`, drains microtasks between scripts, fires `"load"` on external module scripts, and runs before `DOMContentLoaded`.
    - `<script type="module" async>` queues an asynchronous event-loop task (`delaying_load_count` incremented until completion + microtask drain) that does not block HTML parsing or `DOMContentLoaded` but delays `window`'s `load` event.
    - Empty inline `<script type="module"></script>` (no `src`, empty source text) is a no-op per HTML §4.12.1.1 step 17.
  - Wired `dom::run_inserted_script` so dynamically inserted `<script type="module">` (both external `src` and inline!) executes asynchronously via `schedule_async_module_script`, delays `window.load` while the document is still loading, honors the script-already-started slot across `removeChild` + re-insertion and `cloneNode(true)`, and suppresses dynamically inserted `<script nomodule>`.
  - Wired `JsInterpreter::load_xml_page` (`.xhtml` / `application/xhtml+xml` and SVG `<svg:script>`): XHTML `<script type="module">` and `<script nomodule>` execute with module semantics while SVG `<script>` retains SVG `href` / `xlink:href` classic behavior.

## Measured

| Scenario | Before Phase 750 | After Phase 750 |
| :--- | :--- | :--- |
| `<script type="module">window.ran = 1</script>` | Ignored (`window.ran === undefined`) | Runs deferred before `DOMContentLoaded` (`this === undefined`, strict mode, `document.currentScript === null`, top-level `var`/`let` module-scoped) |
| `<script nomodule>window.legacy = 1</script>` (inline, `src`, dynamic) | Executed (`window.legacy === 1`) and fetched `src` | Suppressed with **0** network requests; `<script type="module" nomodule>` still runs |
| Interleaved `<script defer src>` + `<script type="module">` (inline & `src`) | Only classic `defer` ran | Exact FIFO deferred execution order with microtask checkpoint after each script, before `DOMContentLoaded` |
| `<script type="module" async>` and dynamic `appendChild` module scripts | Ignored | Non-blocking async task with `document.currentScript === null`, microtask drain, and `window.load` delay |
| Shared dependency across multiple `<script type="module">` tags | Not supported | Fetched, linked, and evaluated once per document; live bindings shared across scripts; cleared on navigation |
| Cross-origin `<script type="module">` CORS & `crossorigin` | Not supported | `RequestMode::Cors` enforced; `"same-origin"` default/anonymous credentials vs `"include"` for `use-credentials` |
| Broken module re-import (404 / bad MIME / bare specifier / `SyntaxError` / throw) | Re-fetched or uncached | Fetched once; fetch/MIME failure fires `onerror` on `<script>`, while `TypeError`/`SyntaxError`/runtime throws fire `onload` (if `src`) + `window` `error` with `e1 === e2` |

### Differential cross-checks against Headless Chromium 158.0.0

1. **Two-origin live HTTP differential probe** (`build/litebird` vs Headless Chromium `158.0.0` over two loopback HTTP origins):
   - `window` `error` sequence across bare specifier (`TypeError`), re-imported bare specifier, bad export (`SyntaxError`), re-imported bad export, runtime throw, and re-imported runtime throw: **exact match** (`['TypeError:false', 'TypeError:true', 'SyntaxError:false', 'SyntaxError:true', 'RangeError:false', 'RangeError:true']`, confirming `e1 === e2` cached error identity).
   - Network request counts across 14 endpoints (`/nomodule-never.js`: `0`, deduplicated `/shared.js`, `/missing-404.js`, `/bad-mime.js`, `/bare.js`, `/bad-export.js`, `/runtime-throw.js`: `1` each, CORS default / `anonymous` / `use-credentials`, and UTF-8 `U+20AC` = `8364` on a `windows-1252` document): **14 / 14 match**.
2. **Layout reference check (`tools/reference/diff_reference.py` against Chromium `158.0.0`):** a page rendered via `<script type="module">` + suppressed `<script nomodule>` laid out **4 / 4** measured boxes in exact agreement with Chromium `158.0.0` (`0` disagreements).

## Verification

- `make -j4 suite SUITE=tests/suites/750-document-module-scripts-and-nomodule.cpp`: **PASSED** (HTML inline/external/defer/async/nomodule, `type` whitespace & case sensitivity, `this`/strict/lexical isolation, `<base href>`, relative redirect resolution, `data:` MIME validation, cyclic static graphs, namespace exotic `[object Module]`, `import.meta.url`, GC rooting under `Heap::collect_garbage()`, dynamic `appendChild` + already-started slot + `cloneNode`, `<iframe srcdoc>` isolated module map, XHTML + SVG `<script>`, and two-origin loopback HTTP CORS/credentials/MIME/404/error-caching/UTF-8/navigation reset).
- `./build/test_suite`: **765 / 765** engine test suites passed (`0` failures), including updated `page_scripts_run_by_the_rules_of_a_page_load` and all existing module-worker suites (`559`, `575`, `583`, `624`).
- `make security-worker`: **17 / 17** checks passed (`0` failures, including `60 / 60` concurrent Worker startup/exit rounds).
- `make dom-conformance`: **678 / 678 (100.0%)** (`26` files, `0` crashes, `0` timeouts).
- `make check-numbers` and `python3 tools/ci/check_docs.py --base origin/main`: exit `0`.
- Post-push sanitizer check (`AGENTS.md`): `make -j2 asan-suite SUITE=tests/suites/750-document-module-scripts-and-nomodule.cpp`.

## Still open (honest boundaries)

- **Dynamic `import(specifier)` expressions** returning a `Promise` across classic scripts, module scripts, and Workers.
- **`<script type="importmap">`** (`HTMLScriptElement.supports("importmap")` properly remains `false` so pages do not assume import-map resolution works).
- **Top-level `await`** in async ES module graphs.
- **Complex export declaration patterns** in `Worker.cpp`'s source-level module transformer: destructuring exports (`export const { a, b } = obj`, `export const [x] = arr`), comma-separated multi-declarator `export let a = 1, b = 2`, arbitrary string literal export names (`export { x as "a-b" }`), and `import ... with { type: "json" | "css" }` module attributes.
- **`<link rel="modulepreload">`** preloading hints.
