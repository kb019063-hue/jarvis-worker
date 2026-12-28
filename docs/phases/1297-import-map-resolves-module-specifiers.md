# Phase 1297 — an import map resolves the module specifiers a page imports

Task row: **`<script type="importmap">` resolves module specifiers**
(`docs/tasks/general-es-module-semantics-and-transferable-messaging.md`,
"General ES-module semantics and transferable messaging remain open").
Finding 1297.

## 1. What was wrong

`classify_script_element` in `src/js/DomWindowBindings.cpp` knew three
answers — `Classic`, `Module`, `Unsupported` — and a
`<script type="importmap">` was the third. `load_page` returned at it and
`load_xml_page` continued past it, so the element's JSON was parsed by
nothing: no document ever held an import map, and
`resolve_module_specifier` (`src/js/Worker.cpp`) had no map to consult —
its comment said bare specifiers "fail without an import map", and no
page could give it one. Every specifier therefore went through the URL
rules alone: `import "pkg"` failed, `import "lib/deep/x.js"` fetched a
page-relative path, and scopes did not exist.

Chromium 158 does all of it. The oracle built for this phase,
`python3 tools/importmap/probe.py`, serves 26 pages — one per rule of
HTML §6.5.3 — asks Chromium 158 (`build/reference`) and the engine, and
prints both columns: **8 of 26 cases agreed** with the engine built from
`main`. The 18 disagreements were every page that carries a usable map;
the 8 agreements were the pages where ignoring maps happens to equal
having none (no map, a map that is not a map, or a bare specifier under
no map at all).

## 2. How it was measured

```
python3 tools/importmap/probe.py
before:  8 of 26 cases agree
after:  26 of 26 cases agree
```

The tool is committed beside the suite: it spawns its own servers (a
main origin and a cross-origin port), Chromium 158 from
`build/reference`, and the engine, then prints the table with `!` on any
disagreement. Each target module exports `v` as its file's stem, so the
answer names the address that was actually fetched.

## 3. What changed

**New `include/litebird/dom/ImportMap.hpp` + `src/dom/ImportMap.cpp`.**
`parse_import_map(json, base, out)` takes the element's text against the
document's base URL: broken JSON, a top-level array, or an `imports` /
`scopes` value that is not an object refuses the whole map; one bad
entry — a non-string address, a prefix key whose address does not end in
`/`, an address that is no URL — is skipped while the rest stands; scope
keys resolve against the base, longest scope first.
`import_map_resolve(map, spec, referrer, out)` answers a specifier:
the longest scope containing the referrer, falling through to shorter
scopes and then the imports table on a miss, then an exact key, else the
longest prefix key whose address takes the rest of the specifier.

**The document holds the first map that parses.** `ScriptElementKind`
gained `ImportMap`; `classify_script_element` returns it for
`type=importmap`, compared ASCII-lowercase whole the way `module` is;
`register_import_map` (declared beside the classifier, defined in
`DomWindowBindings.cpp`) parses the element's text into
`Document::set_import_map`, which stores only the first map that parses.
`load_page`, `load_xml_page` and `run_inserted_script` call it where
they used to skip or return at the element. A `src` import map is not
fetched — its text is empty, so nothing is set, which is the browser's
answer (the probe's `external-src` case).

**Resolution consults the map before the URL rules.**
`resolve_module_specifier` and `resolve_module_specifier_url` take a
`const dom::ImportMap*` (default null): a hit in the map is the
resolution, only a miss falls through to the absolute/relative/bare
rules that stood. The static graph (`ModuleGraphEngine` in
`Worker.cpp`) and the dynamic `import()` handler
(`DomWindowBindings.cpp`) pass the document's map; a worker has no
document and passes none.

## Verification

`python3 tools/importmap/probe.py` answers **26 of 26 cases agree**,
from **8 of 26** with the engine built from `main`. The suite
`tests/suites/1297-import-map-resolves-module-specifiers.cpp` holds all
26 recorded Chromium answers as its expectations — red on `main` at its
first map case, green with this source, and part of `make -j2 test`.
`python3 tools/ci/check_suites.py` and
`python3 tools/ci/check_docs.py --base origin/main` are run on the
branch; the suite is also run under the sanitizer with
`make -j1 asan-suite SUITE=tests/suites/1297-import-map-resolves-module-specifiers.cpp`.

## Still open

- **Top-level `await`** landed in Phase 874
  (`docs/phases/874-top-level-await-in-modules.md`) while this phase was in
  review; this phase took only the import map.
- Unmeasured against Chromium: a `<base>` element before the map (the
  implementation resolves addresses against
  `document_base_url`, which is `<base>`-aware, but no probe case
  carries one), whitespace around `type=" importmap "` (compared whole,
  like `module`), and a dynamically inserted import map (registered the
  same way as a parser-inserted one).
- Whether a `<script type=importmap src>` that fails to fetch counts as
  the document's first map for a later inline map: the engine treats it
  as no map (nothing is parsed), the probe measured only that no fetch
  happens.
- Import maps in workers do not exist; the worker resolver keeps
  passing none.
