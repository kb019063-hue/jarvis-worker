# Phase 1170: Inserting or replacing with a `DocumentFragment` adopts its children rather than the fragment itself

Row `docs/tasks/1116-a-templates-content-has-the-pages-document.md`, [finding 1170](../findings/1170-inserting-a-fragment-adopted-the-fragment-and-replacement-skipped-adoption.md).

## What was wrong

When #1118 landed, the landing trial `tp` (#1118 note `7712811321`, 295 lines)
showed that `host.appendChild(template.content)` left `template.content`
itself belonging to the page (`template.content.ownerDocument === document`
instead of the template document, as Chromium 158 answers), so anything
appended into that `<template>`'s content afterwards belonged to the page and
was no longer inert. Differential probing across all 17 DOM insertion and
replacement entry points against Chromium 158 exposed two related gaps in
`src/js/DomNodeBindings.cpp`:

1. **`insert_node` adopted a `DocumentFragment` itself before moving its
   children**:
   `insert_node` (`DomNodeBindings.cpp:360`) called `adopt_node(realm, *node, to)`
   unconditionally before checking `node->is_document_fragment()`. Under DOM
   §4.2.4 ("insert"), a `DocumentFragment`'s children are removed from the
   fragment first and each moved child is adopted into `parent`'s node
   document; the `DocumentFragment` itself is never adopted (even when empty).
   Calling `adopt_node` on the fragment overwrote `template.content`'s (or a
   foreign `DocumentFragment`'s) `ownerDocument` across `appendChild`,
   `insertBefore`, single-argument `prepend`/`append`/`before`/`after`, and
   `Range.prototype.insertNode`, destroying `<template>` inertness on reuse.

2. **Multi-argument `ParentNode`/`ChildNode` conversions and replacement
   operations bypassed `adopt_node`**:
   - `nodes_from_arguments` (`DomNodeBindings.cpp:577`) appended arguments to
     its temporary `DocumentFragment` via `Node::append_child`, which updated
     `m_owner` silently via `adopt_child` without running `adopt_node`, so
     custom elements passed to multi-argument `prepend`, `append`, `before`,
     `after`, `replaceWith`, or `replaceChildren` never received
     `adoptedCallback(oldDocument, newDocument)` and foreign `DocumentFragment`s
     skipped per-child adoption steps.
   - `replaceChild`, `replaceWith`, and `replace_all_children` (`replaceChildren`)
     inserted `node` via raw `Node::insert_before` / `Node::append_child`
     without `adopt_node`, skipping `adoptedCallback` for both single
     cross-document elements and `DocumentFragment` children.

## What changed

- **`src/js/DomNodeBindings.cpp`**:
  - Added `adopt_and_insert(Realm&, Node& parent, const std::shared_ptr<Node>& node, const std::shared_ptr<Node>& reference)`:
    for a `DocumentFragment`, takes its children first via `node->take_children()`
    (preserving `node->owner_document()`, updating live `Range` boundaries, and
    emitting one `MutationRecord` on the fragment when non-empty and none when
    empty) and then adopts and inserts each moved child into `parent` in tree
    order; for a non-fragment `Node`, adopts `node` when its `owner_document()`
    differs from `parent`'s document and inserts it before `reference`.
  - Updated `insert_node`, `replace_all_children`, `replaceWith`, and
    `replaceChild` to route child placement through `adopt_and_insert` (removing
    a single `node` from its prior parent before detaching the replaced child in
    `replaceWith` and `replaceChild` while keeping `ChildListBatch` single-record
    observer semantics).
  - Updated `nodes_from_arguments` to append each converted argument into the
    temporary `DocumentFragment` via `pre_insert(realm, *fragment, node, nullptr)`
    per DOM §4.2.6 ("convert nodes into a node").
- **`tests/suites/1170-inserting-a-document-fragment-adopts-its-children.cpp`**:
  Added coverage across all 17 DOM insertion/replacement entry points for
  non-empty and empty `<template>` contents and foreign `DocumentFragment`s,
  `<template>` reuse inertness (`customElements` upgrade suppression and
  `createPattern` on `<img>`), `adoptedCallback` + `connectedCallback` +
  `disconnectedCallback` ordering, `ShadowRoot` + nested `<template>` adoption
  inside fragments, insertion into `template.content`, `Document` / XML
  `Document` root replacement, `MutationObserver` batching, live `Range`
  clamping, `<script>` execution, re-entrant `adoptedCallback` mutations, and
  pre-insertion validation error preservation.

## Verification

- `tp` (#1118 note `7712811321`, 295 lines vs Chromium 158): `main 19` -> `18`
  (`mended 1, LOST 0`; mended `tp moving | the content appended to the page`,
  leaving the 16 `img.complete` lines and 2 `URL`/`readyState` lines).
- `fp` (80-line differential probe across all 17 DOM insertion/replacement
  doors, `MutationObserver` records, live `Range` clamping, and custom element
  reaction order vs Chromium 158): `main 43` -> `0` (`mended 43, LOST 0`).
- `fp3` & `adv` (27 adversarial checks covering `<template>` reuse without
  `innerHTML` reset, `ShadowRoot` + nested `<template>` fragments, insertion
  into `template.content`, HTML/XML `Document` replacement, `Range` extraction
  and contextual fragments, `<script>` + re-entrant `adoptedCallback`, and
  validation failures vs Chromium 158): `mended 18, LOST 0`.
- Two-binary timing on `t.js` (5,000 `<template>` clone + insert iterations):
  `pm1` median `987.0 ms`, `pm2` median `956.2 ms`, `lot` median `943.2 ms`.
- `make -j2 test` (`1057/1057` suites + `114/114` cross-origin),
  `make dom-conformance` (`678/678`), `make conformance` (`1973/1973`),
  `make xml-conformance` (`1718/1718`), `make wpt` (`9570/9824`, `0` unlisted),
  `make diff-ranges`, `make diff-collections`, `make diff-refusals`,
  `make diff-events`, `make diff-walkers`, `make gc-oracle`, and
  `make -j2 asan-suite SUITE=tests/suites/1170-inserting-a-document-fragment-adopts-its-children.cpp`.
