# 1118. The HTML parser, `set_owner_document`, and `adoptNode` left `<template>` contents without their inert document, and `load_image_and_animation_for_element` decoded images in windowless documents

Reproducing `docs/tasks/1116-a-templates-content-has-the-pages-document.md`
against `pld` (#1108 note `7690292484`, 209 lines) and Chromium 158 traced the
two failures to three engine boundaries:

1. **`<template>` content ownership across HTML parsing, tree adoption, and
   cloning**:
   `Document::createElement("template")` (`DomDocumentBindings.cpp`) and
   `XmlDom.cpp` already bound `m_template_contents` to `doc->template_document()`,
   whereas `HtmlTreeBuilder::create_element_for_token` created
   `m_template_contents` with no `owner_document()`. Children appended into
   `current_insertion_target()` inherited `nullptr`, so `Node.ownerDocument`
   (`DomNodeBindings.cpp:1098`) fell back to the active realm's `document`
   (`template.content.firstChild.ownerDocument === document`) and custom
   elements inside parsed `<template>` markup bypassed `definition_for`'s
   `owner_document() != realm.document` guard (`DomObserverBindings.cpp:369`).
   In addition:
   - `Document::template_document()` created a fresh `Document` even when `this`
     was already a template document (`m_is_template_document`), breaking HTML
     §4.12.3's idempotent "associated inert template document" rule on nested
     `<template>` elements, and kept default `"text/html"` `contentType` when
     its host was XML/XHTML/SVG (`!m_is_html`, where Chromium 158 answers
     `"application/xml"`);
   - `Node::set_owner_document`, `HtmlTreeBuilder::clone_node_tree`,
     `markup_target`, `clone_node` (`document.cloneNode(true)` and deep nested
     templates), and `adopt_node` (`adoptedCallback` `(oldDoc, newDoc)`
     arguments and shadow+template-including tree order) did not propagate
     `owner->template_document()` into `Element::m_template_contents`;
   - `trace_wrapper` (`DomBindings.cpp`) did not mark
     `Document::existing_template_document()`, allowing JS wrappers and expandos
     on `template.content.ownerDocument` to be collected across GC.

2. **Image decoding in windowless documents**:
   `load_image_and_animation_for_element` (`LayoutTree.cpp`) decoded `<img>`
   sources without checking whether `el.owner_document()` was created without a
   browsing context (`template_document()`, `DOMParser.parseFromString`,
   `createHTMLDocument`, `createDocument`, `new Document()`,
   `document.cloneNode()`, or `m_fragment_document`). Returning `nullptr` when
   `doc && doc->is_windowless()` stops `LayoutTree`, `drawImage`,
   `OffscreenCanvas`, `createPattern`, and `createImageBitmap` from treating
   windowless images as loaded, removing the need for #1108's one-off
   `owner->has_window()` check in `createPattern` while keeping standalone C++
   `HtmlParser` -> `LayoutTree` renders and removed-frame `<img>` elements
   intact.

3. **`drawImage` Web IDL overload resolution and `ToNumber` conversions on
   `DrawSourceKind::Unusable`**:
   Once windowless `<img>` elements return `DrawSourceKind::Unusable`,
   `install_draw_image` (`DomHtmlBindings.cpp`) needed to reject invalid
   argument counts (`< 3` or `4, 6, 7, 8`) before source extraction, accept
   `>= 9` arguments as the 9-argument overload, and convert numeric coordinates
   via `to_double` before returning `undefined()`.

Resolved in [Phase 1118](../phases/1118-a-templates-content-has-its-own-document.md);
`HTMLImageElement.prototype.complete` remains open in
`docs/tasks/1116-a-templates-content-has-the-pages-document.md`.
