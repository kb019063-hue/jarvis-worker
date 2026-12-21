# Finding 1297: the import map was parsed by nothing

## What was wrong

A `<script type="importmap">` is a page's table of module specifiers:
HTML §6.5.3 asks it before any URL rule, so `import "pkg"` can name a
real address, a prefix key `lib/` can stand for a directory, and a
scope can answer differently for modules under `/features/` than
elsewhere. The engine's classifier had no answer for the element's
type — `classify_script_element` returned `Unsupported`, `load_page`
returned at it — so the JSON was parsed by nothing, no document ever
held a map, and `resolve_module_specifier` resolved every specifier by
URL alone. Its own comment admitted the gap: bare specifiers "fail
without an import map", and nothing could give it one.

Chromium 158 answers every shape. `python3 tools/importmap/probe.py`
serves the 26-case matrix (exact and prefix keys, longest prefix,
scopes rooted and `./`-relative with fall-through, relative and
cross-origin absolute addresses, broken JSON, a top-level array,
`imports` that is not an object, a non-string address, a prefix address
without its trailing slash, the first map winning over later and
invalid earlier ones, a map after a module script, `src` maps,
dynamic `import()`) to both browsers: **8 of 26 cases agreed** with the
engine built from `main`, the agreements being only the pages where
ignoring maps equals having none.

## What changed

New `litebird::dom::ImportMap` (`include/litebird/dom/ImportMap.hpp`,
`src/dom/ImportMap.cpp`): `parse_import_map` refuses a text that is not
a map (broken JSON, top-level array, `imports`/`scopes` that are not
objects) and skips individual bad entries, resolving every address
against the document's base; `import_map_resolve` answers longest
scope first with fall-through, then exact key, then longest prefix key.
`ScriptElementKind::ImportMap` classifies the element;
`register_import_map` stores the first map that parses on the `Document`
from `load_page`, `load_xml_page` and `run_inserted_script`;
`resolve_module_specifier(_url)` takes the map and asks it before the
URL rules, and the static graph and dynamic `import()` pass the
document's map (workers pass none). `src` maps are not fetched.

## Verification

```
python3 tools/importmap/probe.py
before:  8 of 26 cases agree
after:  26 of 26 cases agree
```

The suite `tests/suites/1297-import-map-resolves-module-specifiers.cpp`
pins all 26 recorded Chromium answers (one document per case, targets
served from an origin root, the cross-origin case from a loopback that
answers `Access-Control-Allow-Origin: *`), red on `main` and green with
this source, inside `make -j2 test`.
`python3 tools/ci/check_suites.py` and
`python3 tools/ci/check_docs.py --base origin/main` pass on the branch;
`make -j1 asan-suite SUITE=tests/suites/1297-import-map-resolves-module-specifiers.cpp`
runs the suite under the sanitizer.

## Still open

- Top-level `await` — the other Still-open item of the task's row — landed
  in Phase 874 while this was in review.
- Unmeasured against Chromium: `<base>` before the map, whitespace
  around `type`, a dynamically inserted map, and whether a failed `src`
  map counts as the document's first map.
- Import maps do not exist in workers; the worker resolver passes none.
