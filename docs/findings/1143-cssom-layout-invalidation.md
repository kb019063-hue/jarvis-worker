# Finding 1143: two stylesheet models (investigation)

The script-facing CSSOM and the layout resolver read separate models. CSSOM
writes call `touch_sheet` in `src/js/DomStyleBindings.cpp`, advancing a style
generation used by computed style. For an element-owned sheet this neither
updates the original style element text nor gives the changed rules to
`DocumentStyles::build_resolver`. That resolver reads the element's original
text (or the linked resource). `Document::ensure_layout` also only checks the
DOM tree version, which a CSSOM edit does not change.

An adopted sheet has a serialized `Document::AdoptedStyleSheet` record and
`touch_sheet` refreshes it; this alone does not invalidate a layout that has
already run, and the same constructed sheet may be adopted by multiple
documents. An implementation must account for document lifetimes and avoid
assuming the currently running realm is the only affected owner. For linked
sheets, preserving resource origin and `@import` resolution matters. Replacing
`<style>` text to force a reflow is not equivalent to changing its CSSOM.

Independent baseline: 94 Chromium 158 readings, 22 wrong on the base, all
width/offset readings. Command and reproducible probe: Phase 1143. No fix is
claimed here yet.
