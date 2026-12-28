# Phase 1118: A `<template>`'s content belongs to its associated inert document, and an image in a windowless document never loads

Row `docs/tasks/1116-a-templates-content-has-the-pages-document.md`, [finding 1118](../findings/1118-the-html-parser-never-gave-a-templates-content-its-document.md).

## What was wrong

When #1108 landed on 14 December 2026, the landing page `pld` (#1108 note
`7690292484`, 209 lines) showed that `<template><img></template>` answered
`i.ownerDocument === document` as `true` and painted `(255, 0, 0, 255)` via
`createPattern` where Chromium 158 answered `false` and `null`, and that
`drawImage` still painted images from every windowless document because
`load_image_and_animation_for_element` decoded `src` regardless of whether
`img.owner_document()` had a browsing context:

1. **HTML parser, fragment parser, `markup_target`, cloning, and adoption left
   `<template>` contents without their associated inert template document**:
   `Document::createElement("template")` (`DomDocumentBindings.cpp`) already
   assigned `doc->template_document()` to `m_template_contents`, and `XmlDom.cpp`
   did the same for XHTML `<template>` elements, yet:
   - `HtmlTreeBuilder::create_element_for_token` created `m_template_contents`
     without calling `set_owner_document(m_document->template_document())`.
     Its fragment `m_owner_document` stayed empty, so every child inserted into
     `current_insertion_target()` during HTML parsing received a null
     `owner_document()`, causing `Node.ownerDocument` (`DomNodeBindings.cpp:1098`)
     to fall back to the active realm's `document` (`i.ownerDocument === document`)
     and letting `definition_for` (`DomObserverBindings.cpp:369`) upgrade custom
     elements inside parsed `<template>` contents prematurely.
   - `Document::template_document()` was not idempotent on a template document
     itself (`TDoc.createElement("template").content.ownerDocument !== TDoc`),
     forcing nested `<template>`s (`<template><template><img></template></template>`)
     onto a chain of fresh documents instead of sharing `TDoc`, and left an
     XHTML/XML host's template document at default `"text/html"` instead of
     `"application/xml"`.
   - `Node::set_owner_document` did not walk into `Element::m_template_contents`
     with `owner->template_document()`, so adopting a fragment from
     `HtmlParser::parse_fragment` (`innerHTML`, `insertAdjacentHTML`,
     `Range.createContextualFragment`, `shadowRoot.innerHTML`) left `<template>`
     contents stranded on `m_fragment_document`.
   - `HtmlTreeBuilder::clone_node_tree` (`<selectedcontent>`), `markup_target`
     (`DomElementBindings.cpp`), `clone_node` (`DomNodeBindings.cpp`, including
     `document.cloneNode(true)` and recursive deep `<template>` chains), and
     `adopt_node` (`DomNodeBindings.cpp`, custom element `adoptedCallback`
     `(oldDocument, newDocument)` arguments and shadow+template-including tree
     order) did not propagate `target_doc->template_document()`.
   - `trace_wrapper` (`DomBindings.cpp`) did not mark `existing_template_document()`
     from a live host `Document` wrapper, allowing `template.content.ownerDocument`
     expandos to be collected across GC.

2. **Images in windowless documents decoded and painted as if loaded**:
   `load_image_and_animation_for_element` (`LayoutTree.cpp`) decoded `<img>`
   sources without checking whether `el.owner_document()` was windowless
   (`template_document()`, `DOMParser.parseFromString`,
   `DOMImplementation.createHTMLDocument` / `createDocument`, `new Document()`,
   `document.cloneNode()`, or `m_fragment_document`), while preserving two
   essential invariants:
   - standalone C++ `HtmlParser` -> `LayoutTree` / `BitmapRenderer` pipelines
     have no `JsInterpreter` (`script_object() == nullptr`) and are not marked
     `m_windowless`, so they continue decoding images normally;
   - a detached `<iframe>`'s `contentDocument` was created for a frame window
     (`m_has_window == true`), so `is_windowless()` is `false` and an `<img>`
     loaded before frame removal keeps its decoded image, matching Chromium 158
     (`pld` and `1108-lander-pla`).

3. **`drawImage` overload resolution and argument conversion on unusable images**:
   When a windowless `<img>` now returns `DrawSourceKind::Unusable` in
   `draw_source_from`, `install_draw_image` (`DomHtmlBindings.cpp`) previously
   returned `undefined()` immediately before checking argument count (`4, 6, 7, 8`
   arguments, or `> 9` arguments) and before converting numeric coordinates via
   `ToNumber`.

## What changed

- **`include/litebird/dom/Document.hpp`, `src/dom/Document.cpp`**:
  Added `existing_template_document()`, `set_windowless(bool)`, `is_windowless()`
  (`!m_has_window && (m_windowless || script_object() != nullptr)`), and
  `m_is_template_document`. Made `Document::template_document()` idempotent
  when called on a template document itself, marked it `m_windowless = true`,
  kept `QuirksMode::NoQuirks` (`CSS1Compat`), and matched `m_is_html`
  (`"text/html"` for HTML documents, `"application/xml"` for XML/XHTML/SVG
  documents).
- **`src/dom/Node.cpp`**:
  Updated `Node::set_owner_document` to carry `{Node*, std::shared_ptr<Document>}`
  work items and propagate `doc ? doc->template_document() : nullptr` into
  `Element::m_template_contents` iteratively.
- **`src/js/DomBindings.cpp`**:
  Marked `Document::existing_template_document()` in `trace_wrapper` so JS
  wrappers and expandos on `template.content.ownerDocument` survive GC while
  their host `Document` wrapper lives.
- **`src/html/HtmlTreeBuilder.cpp`, `src/js/DomElementBindings.cpp`,
  `src/js/DomDocumentBindings.cpp`, `src/js/DomNodeBindings.cpp`**:
  Assigned `m_document->template_document()` to `<template>` contents in
  `create_element_for_token`, `clone_node_tree`, and `markup_target`; marked
  fragment, `DOMParser`, `createHTMLDocument`, `createDocument`, `new Document()`,
  and cloned `Document` instances `set_windowless(true)`; made `clone_node`
  iterative across `<template>` contents (binding templates inside
  `document.cloneNode(true)` to the cloned document's `template_document()`);
  and updated `adopt_node` to fire `adoptedCallback(oldDoc, newDoc)` in
  shadow-and-template-including tree order with each template subtree's own
  `(old_tdoc, new_tdoc)` pair.
- **`src/layout/LayoutTree.cpp`, `src/js/DomHtmlBindings.cpp`**:
  Returned `nullptr` at the top of `load_image_and_animation_for_element` when
  `doc && doc->is_windowless()`, removed #1108's now-redundant `owner->has_window()`
  special case in `createPattern`, and updated `install_draw_image` to check
  Web IDL argument counts (`3`, `5`, or `>= 9`) before `draw_source_from` and
  convert numeric arguments via `to_double` before returning `undefined()` on
  `DrawSourceKind::Unusable`.
- **`tests/suites/1118-a-templates-content-has-its-own-document.cpp`**:
  Added coverage across HTML/XML/quirks/fragment parsing, nested `<template>`
  idempotence, custom element inertness and `adoptedCallback` ordering, GC
  wrapper survival, `drawImage` Web IDL conversions, and windowless vs
  window-bearing `<img>` behavior in `drawImage`, `OffscreenCanvas`,
  `createPattern`, `createImageBitmap`, and `LayoutTree`.

## Verification

- `pld` (#1108 note `7690292484`, 209 lines vs Chromium 158): `main 41` ->
  `23` (`mended 18, LOST 0`; the remaining 23 lines are 16 `complete` lines,
  5 `naturalWidth` lines under #1006, and 2 removed-frame accessor lines under
  #1111).
- `tests/canvas/check_1108_async.py` (`pla`, 454 readings vs Chromium 158):
  `0 LOST`.
- `pat` (`gen_1108_lander_pat.py`, 1,985 lines vs Chromium 158): `0 LOST`.
- `tpldraw` (92-line browser-differential probe across all `<template>` doors
  and 19 image origins vs Chromium 158): `main 58` -> `1` (`mended 57, LOST 0`;
  sole remaining line is unimplemented `Element.prototype.setHTMLUnsafe`).
- `make -j2 test` (`1011/1011` suites + `114/114` cross-origin), `make dom-conformance`
  (`678/678`), `make conformance` (`1973/1973`), `make xml-conformance`
  (`1718/1718`), `make wpt` (`9570/9824`, `0` unlisted), `make gc-oracle`, and
  `make -j2 asan-suite SUITE=a_templates_content_has_its_own_document`.
