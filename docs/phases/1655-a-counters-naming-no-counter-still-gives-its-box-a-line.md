# Phase 1655 — a `counters()` naming no counter still gives its box a line

**Phase 1655, [finding 1655](../findings/1655-a-counters-naming-no-counter-gave-no-text.md).**
The first still-open bullet of
[the generated-box row](../tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md)
(host `docs/tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md`):
a `counters()` that names no counter in scope made no text in the engine's
layout, so its generated box got no line and the used-size reader answered
`auto`/`auto`, where Chromium 158 gives the box its line (CSS Lists 3 §4:
`counter()` of a counter that does not exist is `0`, and Chromium 158
renders `counters()` of such a counter the same way).

## What was wrong

Measured on `main` `6a524ddb8` against Chromium 158.0.0.0
(`tools/watch/chrome.sh`), 300px hosts in `font: 16px/12px monospace`,
block-level `::before`:

| `content` | Chromium 158 | here before |
| :--- | :--- | :--- |
| `counters(c, ".")`, no counter `c` anywhere | host 12px, `300px`/`12px` | host 0px, `auto`/`auto` |
| `counter(c)`, same | host 12px, `300px`/`12px` | host 12px, `300px`/`12px` |
| `""` | host 0px, `300px`/`0px` | host 0px, `300px`/`0px` |
| `counters(c, ".")` with `counter-reset: c 5` | host 12px | host 12px |
| `counters(c, ".")` inline | host 12px, `auto`/`auto` | host 12px, `auto`/`auto` |

An inline-block generated box gave the shape away: Chromium 158 answers a
one-glyph used width (`9.64062px` at this font) for
`content: counters(nope, ".")` — the exact width of its `counter(nope)`
and of its literal `"0"` beside it — where an empty string measures 0px.
Chromium lays out the nonexistent-counter value for `counters()`; the
engine evaluated both functions against a name→stacks map and returned
the empty string for `counters()` when the name was absent
(`eval_counters_function`), so no text node was ever built and the block
formed no line box.

## What changed

- `src/css/StyleResolver.cpp`: `counters()` over no in-scope counter now
  renders the nonexistent-counter value in the style asked
  (`format_counter_value(0, style)`), as `counter()` already did.
  Evaluation runs against an in-scope **list** in push order (outer scopes
  first) rather than only a map, so one scope serves both functions and
  the joins a `counters()` makes keep their nesting order. With no scope
  at all — style resolution, which has none to look in — both functions
  still evaluate to nothing, as before: suite 364's oracle for the
  resolved `content` of a pseudo-element is unchanged, and the layout's
  counter-aware evaluation is the one that paints.
- `src/layout/LayoutTree.cpp`: `CounterContext` keeps the pushed order
  beside its stacks (`ordered`, rewritten in place by set/increment at
  the innermost entry, rebuilt by `restore`), and `generated_box` hands
  that ordered scope to the evaluation. The evaluated text is kept even
  when empty, so a list that evaluates to nothing (`no-open-quote` alone,
  a `none`-styled counter) still answers `300px`/`0px` from the reader
  instead of `auto`.
- `tests/suites/1655-a-counters-naming-no-counter-still-gives-its-box-a-line.cpp`:
  the defect in its block, inline, grid-item and fixed-height shapes, with
  `counter()` and `""` as controls.

The reader in `src/js/DomStyleBindings.cpp` is unchanged: it already
answered from the text the layout kept (Phase 1249); the text just had to
exist.

## How it was verified

- `make -j2 suite SUITE=tests/suites/1655-a-counters-naming-no-counter-still-gives-its-box-a-line.cpp`
  prints **1 suite(s) passed**. Before the change it failed at the first
  `counters()` row (`a:12 300px 12px`); the `counter()` and `""` controls
  passed throughout.
- The neighbouring suites pass alone: 1249 (the generated used size for
  counter content — 48 of 48 rows), 364 (generated content lists),
  990 (the block-level generated box), 930 (`getComputedStyle` for
  `::before`/`::after`), 385 (counters in content), 204 (a counter written
  where the walk found it), 1181, 1276 and 1631 (the flex/grid item forms).
- Chromium 158 probes beyond the suite (`/tmp/probe1655`, measured with
  `tools/watch/chrome.sh`): an inline-block and a flex-item box of
  `counters(nope, ".")` answer the one-glyph width in both engines
  (9.64px, font metrics aside); a `none`-styled `counters()` is 0px in
  both; two `counters()` of absent counters take one line in both.
- The rest of the done list, on this head: `make conformance` 1,973/1,973;
  `make js-conformance` 1,202/1,203 (0 crashes, 0 timeouts);
  `make dom-conformance` 678/678; `make url-conformance` 1,188/1,188;
  `make xml-conformance` 1,718/1,718 (2,585 documents);
  `make wpt` 19,828/20,800 subtests in 507 files, 972 listed failures,
  **0 unlisted**; `make diff-trees` 1,500 trees equal in each of its four
  runs; `make diff-xml` 4,000 documents, 0 DIFFER, and 3,000/3,000 round
  trips (lxml from a virtualenv, as on Phase 1631).
- `make -j2 test` in this sandbox: 1,262 suites passed, then
  `module_worker_static_graph_loading_and_refusal` aborted on its
  `wait_for` bound beside a long run — the documented timing class in the
  Makefile's stretch notes. Run from that suite as a
  `LITEBIRD_SUITE_CUTS` stretch it passes first, and the remaining 148
  suites pass with it: 1,262 + 148 = the binary's 1,410 engine suites, in
  two processes. The sanitizer build is CI's here (4 GB; see the pull
  request).

## What is still open

- Row 126's remaining bullets: `close-quote` at quote depth 0 (and the
  `quotes` property generally), `url()`/alternative-text lists, a
  non-content-list `var()` painting, and the computed `content` of a
  `var()` list. None is touched here.
- Counter scoping by sibling resets: measured in passing, a reset on a
  following sibling stacks a second scope here (`counters()` joins
  `3.5`) where Chromium 158 shadows it (one value). That is `main`'s
  behaviour before this phase and is not this row's bullet; suite 385's
  ancestor-nesting cases are unaffected.
