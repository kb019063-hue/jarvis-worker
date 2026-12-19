# 1250. `HTMLImageElement.prototype.complete` returned `!src || src->empty()` and no asynchronous image request state existed

Probing `pld` (`docs/tasks/1116-a-templates-content-has-the-pages-document.md`),
`pla` (`tests/canvas/1108-lander-pla.js`), and eight differential scripts against
Chromium 158.0.0 showed why `img.complete` and image `load`/`error` timing
diverged across active, windowless, parsed, fragment, cloned, and adopted
elements:

1. **`complete` was a stateless attribute check**:
   `src/js/DomHtmlBindings.cpp:2284` returned `!src || src->empty()`. Any
   `<img>` with a non-empty `src` stayed `complete === false` permanently —
   including after loading, after a decode error, inside windowless documents
   (`<template>`, `createHTMLDocument`, `DOMParser`, XML `createDocument`), and
   after `crossOrigin` or empty `src=""` updates.
2. **No DOM lifecycle path initiated or cancelled an async image request**:
   - Attribute mutations (`src`, `srcset`, CORS-state-changing `crossorigin` when
     `src`/`srcset` is present) never queued a task, never checked a per-window
     list of available images, and never marked `complete === false` while
     in-flight or delayed `window.onload`.
   - Setting `src=""` (present and empty, without `srcset`) did not queue the
     asynchronous `error` task required by HTML §4.8.4.3.7 step 8 while keeping
     `complete === true` synchronously.
   - Changing `crossOrigin` when the CORS settings state did not actually
     change (e.g. setting `'anonymous'` again inside `onload`) needed to be a
     no-op to avoid re-queuing loads in an infinite loop, while `data:` URLs
     keep the same availability key across CORS modes so `complete` stays
     `true` synchronously on a loaded `data:` image.
   - Parser insertion into an active document (`note_connected`), fragment
     parsing (`parse_fragment`, `set_inner_markup`), cross-document adoption
     (`adopt_node`), and cloning (`clone_node`) did not start, preserve, or
     cancel per-element generation-gated image requests, nor did parser
     insertion decode inline `data:` URLs synchronously before async `load`
     dispatch so inline `<script>` and `DOMContentLoaded` see `complete === true`.

Resolved in [Phase 1250](../phases/1250-an-images-complete-reflects-its-async-load-state.md).
