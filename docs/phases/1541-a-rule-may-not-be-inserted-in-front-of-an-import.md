# Phase 1541: A rule may not be inserted in front of an `@import`

Roadmap Wave 3 row 18 (*CSSOM*), the line
[task 947](../tasks/947-a-sheets-rule-list-has-no-import-namespace-or-layer-statement.md)
recorded and this engine never answered —
[finding 1541](../findings/1541-the-import-side-of-the-ordering-was-unchecked.md).
Phase [928](928-misplaced-css-import-errors.md) taught `insertRule` that a
misplaced `@import` is a `HierarchyRequestError`; this phase teaches it the
other direction — that nothing may be put in front of an `@import`.

## What was wrong

CSSOM §6.4.2 inserts the rule and then says an `@import` may only precede the
other rules, so a rule that would stand *before* one is refused with a
`HierarchyRequestError`. The engine checked two of those ordering facts:

```cpp
for (std::size_t i = 0; i < index; ++i)          // an import after a rule: refused
    if (!earlier->is_import() && !earlier->is_layer_statement()) throw HierarchyRequestError;
for (std::size_t i = index; i < rules.size(); ++i)
    if (held->is_namespace()) throw HierarchyRequestError;   // before a @namespace: refused
```

and not the third: the loop that looks forward for a `@namespace` never looked
forward for an `@import`, so

```js
sheet.insertRule('p { color: red }', 0)   // sheet text: @import url(a.css);
```

returned `0` and left `CSSStyleRule,CSSImportRule` behind. Chromium 158 throws
`HierarchyRequestError` and leaves the sheet alone.

## The mend

The forward loop now refuses an `@import` the same way it refuses a
`@namespace` — one `if` beside the other, in `insertRule`'s refusals. The
exceptions stay the exceptions the older checks already made: an `@import`
inserted in front of an `@import` is still fine (both are imports), and a
`@layer` statement may stand in front of an import, so
`insertRule('@layer a;', 0)` on an import-first sheet is still taken.

## Measured

Chromium 158.0.8127.0, 28 December 2026. Twenty insertions, each into a sheet
of its own, `kinds` being the rule list after the call:

`@import` first · `insertRule` at 0 of a style rule, a `@media`, a `@supports`,
a `@keyframes`, a `@font-face`, a `@container` → `HierarchyRequestError`,
`CSSImportRule` (all six were inserted before) · at 1 of
`import; style; style` and at 2 of `import; style` → taken, the import still
first · `@layer a;` at 0 of an import-first sheet and at 1 of
`import; style` → taken · `@import` at 1 of a style sheet → `HierarchyRequestError`
(Phase 928) · a style rule at 0 of a `@namespace` sheet and at 1 of
`import; namespace`, `@import` at 0 of a `@layer`-first sheet →
`HierarchyRequestError` (already right) · a style rule at 2 of
`import; namespace` → taken · `@namespace` at 0 of an import-first sheet →
`InvalidStateError` · `@import` at 0 of a namespace sheet → taken · `@charset`
at 1 → `SyntaxError` · `@import` into a constructed sheet → `SyntaxError` · an
index past the end → `IndexSizeError`. **All twenty agree.**

The suite was run against the base build first and failed on exactly the six
lines the mend adds (`style0Import: ok 0 CSSStyleRule,CSSImportRule not throw
HierarchyRequestError CSSImportRule`, and the five like it), then passed on the
mended build.

## Still open

The same insertion of a rule kind the engine cannot parse yet — `@page`,
`@property`, `@counter-style`, `@view-transition`, `@scope` — still answers
`SyntaxError` where Chromium answers `HierarchyRequestError`: Chromium parses
the rule and then refuses its place, and this engine has no such rule to place.
That is the subset parser's gap, not this ordering rule's (six measured lines,
named in [task 947](../tasks/947-a-sheets-rule-list-has-no-import-namespace-or-layer-statement.md)).
