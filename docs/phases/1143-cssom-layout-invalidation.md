# Phase 1143: CSSOM stylesheet changes and layout (in progress)

Task: `docs/tasks/1140-a-sheet-that-a-script-changes-is-not-laid-out-again.md`.

This phase is a draft. No engine fix or regression suite is present yet.
The independent page `tests/dom/1143-cssom-layout.html` and its script
measure deletion, insertion, declarations, selector and nested media edits,
disabling and re-enabling, first reads, text replacement, and detachment.
The page records both CSSOM answers and geometry. Its original `<style>` text
is checked after rule edits: CSSOM changes must not mutate that text.

On the unmodified base `e259f78`, Chromium 158 and the engine gave 94
readings, of which 22 differed. Each of those is a width or offsetWidth after
one of the CSSOM edits. Reproduce with a copy of the base binary at
`/tmp/watch/pm/litebird`:

```
WATCH_SANDBOX="$PWD" bash tools/watch/try.sh tests/dom/1143-cssom-layout
```

The jsdom 31 comparison gives 57/94 equal; jsdom does not lay out geometry,
so its zero offsets and `auto` widths are not a geometry reference:

```
python3 tools/conformance/compare_with_jsdom.py tests/dom/1143-cssom-layout.html tests/dom/1143-cssom-layout.js
```

Still needed: a design that supplies the updated CSSOM sheet to layout without
changing the DOM's source text, correctly invalidates the affected documents,
handles stylesheet ownership and lifecycle, and keeps the engine's original
resource resolution. Add regression tests and verify all checks and landing
requirements before finishing this draft.
