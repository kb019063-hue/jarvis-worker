# Finding 750 — `HTMLScriptElement.supports("module")` answered `true` while pages dropped `<script type="module">` and ran `<script nomodule>`

**Severity:** major web-compatibility and feature-detection breakage across modern web pages. Any HTML, XHTML, or `<iframe>` document using `<script type="module">` silently treated the script as an inert data block AND executed `<script nomodule>` fallback bundles — while `HTMLScriptElement.supports("module")` reported `true` and `"noModule" in HTMLScriptElement.prototype` reported `true`, defeating both declarative module/nomodule differential serving and imperative feature checks.

**Found by:** inspecting the live-web browsing weaknesses of Litebird against `docs/tasks/general-es-module-semantics-and-transferable-messaging.md` (row 8) and tracing every `<script>` entry point (`DomHtmlBindings.cpp`, `DomWindowBindings.cpp`, `JsInterpreter.cpp`, and `Worker.cpp`).

## What else was hidden underneath

Bringing `<script type="module">` onto `Window` documents also exposed five pre-existing bugs in the static ES-module graph implementation in `src/js/Worker.cpp` that module-worker tests had not exercised:

1. **Module namespace and import-environment getters captured `JsValue` handles inside `std::function` (`NativeFn`) instead of `Extra::captured` (`set_payload_captured`).** Because `CellRef` inside `std::function` increments `handle_count` invisibly to the GC, every linked ES module permanently pinned `own_exports`, `exports`, `source_record->exports`, and the enclosing realm's prototype graph even after the `Worker` or `JsInterpreter` shut down — caught immediately when `automatic_gc_reclaims_churn_without_calling_gc` ran after our new module suite.
2. **`ObjectClass::ModuleImportEnvironment` inherited `Object.prototype` (`prototype != nullptr`).** Because `with (imports)` resolves identifiers via prototype lookup on the environment object when `prototype != nullptr` (`JsInterpreter.cpp`), bare references to `toString`, `valueOf`, or `hasOwnProperty` inside any ES module resolved to `Object.prototype` methods instead of `globalThis` bindings or throwing `ReferenceError`.
3. **`instantiate_record` defined temporary `__litebird_mod_init_*` and `__litebird_mod_ns_*` properties on `global_env()`** and deleted them afterward. On a `Window` global object (and even on `DedicatedWorkerGlobalScope`), global property mutations are observable to scripts and DOM named-access machinery during linking.
4. **`export default function f() {}` and `export default class C {}` were rewritten into `const __litebird_default_export = function f() {};` expressions.** That turned function/class declarations into expressions — hiding `f` and `C` from the rest of the module's own lexical scope (`export default function f() {} f()` threw `ReferenceError`) and failing if followed by code on the next line without a semicolon.
5. **Module record errors (`[[ParseError]]` and `[[EvaluationError]]`) and failed network/MIME fetches were not cached in the module map.** Re-importing a broken module re-fetched its 404/MIME error or constructed a fresh `SyntaxError`/`TypeError`/runtime error object instead of rethrowing the identical cached error (`e1 === e2`) required by HTML §8.1.6.3 / ECMA-262 §16.2.1.5.3.

## Why it survived

- **Split between IDL surface and loader execution.** `DomHtmlBindings.cpp` implemented the IDL surface of `HTMLScriptElement` (`type`, `noModule`, `crossOrigin`, and `HTMLScriptElement.supports("classic" | "module")`) for DOM conformance tests before any ES-module loader existed, while `DomWindowBindings.cpp` and `JsInterpreter.cpp` gated script execution on `is_classic_script(el)` alone.
- **Module graphs lived inside `Worker.cpp` only.** Phases 66, 105, 416, 559, 575, 583, and 624 built and refined static ES-module linking exclusively inside `Worker::execute` (`new Worker(url, { type: "module" })`), never extracting the module map/linker so `Window` documents could share it.
- **`test_suite.cpp` pinned the temporary absence.** `page_scripts_run_by_the_rules_of_a_page_load` asserted `<script type="module">order.push("module")</script>` did *not* run, keeping the gap invisible to regression runs until module scripts were deliberately implemented.

## Origin

Checked with `git log -S` and `git log --oneline`:

- Commit `7ef8a89bb` (*"DOM bindings: HTMLElement and the HTML element interfaces"*): added `HTMLScriptElement.supports(type)` returning `type == "classic" || type == "module"` and `noModule` reflection in `src/js/DomHtmlBindings.cpp`.
- Commits `b5b577774` (*"DOM bindings wired in"*) and `d952524cc` (*"One way to load a page's scripts, used by the CLI and the shell"*): gated dynamic and parser-driven script execution on `is_classic_script` without `nomodule` suppression or `type="module"` handling.
- Commits `dc3a03e2f` (Phase 559) and `634b35d26` (Phase 624): introduced `ObjectClass::ModuleImportEnvironment` without `prototype = nullptr` and temporary `global_env()` property installation during module instantiation in `src/js/Worker.cpp`.

## Lesson

Never advertise runtime capability through a feature-detection API (`HTMLScriptElement.supports("module") === true`) while the execution pipeline drops the feature — pages use feature detection to choose between modern and fallback code paths, so advertising support without executing the path breaks *both* paths at once. And when sharing a language subsystem between Worker and Window realms, keep internal linker plumbing off the global object and give synthetic `with`-scope records a `null` prototype from day one.
