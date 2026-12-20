# Phase 1250: An `<img>` element's `complete` reflects its asynchronous load state

Row `docs/tasks/1116-a-templates-content-has-the-pages-document.md`,
[finding 1250](../findings/1250-an-images-complete-was-always-false-and-never-queued-loads.md).

## What was wrong

`HTMLImageElement.prototype.complete` (`src/js/DomHtmlBindings.cpp:2284`) was a
stub returning `!src || src->empty()`, and nothing updated image request state
when an `<img>` attribute changed, when a parser/fragment element entered an
active document, or when an element was cloned or adopted:

1. Any `<img>` with a non-empty `src` returned `complete === false` forever —
   even after `onload`, on windowless documents (`<template>`,
   `createHTMLDocument`, `DOMParser`, `createDocument`), after `onerror` on a
   broken URL, and after `src` was cleared.
2. Setting `src`, `srcset`, or `crossOrigin` on an active document's `<img>` (or
   adopting/importing an `<img>` into an active document, or cloning a loading
   `<img>`, or parsing an `<img>` via fragment APIs) never queued an asynchronous
   decode/fetch task, never fired `load`/`error`, never updated a window's list
   of available images, and never delayed `window.onload` for in-flight image
   requests.
3. Conversely, when `src` changed in a script turn, nothing distinguished an
   already-available URL (which stays `complete === true` synchronously and
   re-fires `load` asynchronously) or a present empty `src=""` without `srcset`
   (which is `complete === true` synchronously and queues an `error` event)
   from an uncached URL (which is `complete === false` synchronously until its
   queued task finishes).

## What changed

- **`include/litebird/dom/Element.hpp`**: Added `Element::ImageLoadState`
  (`Unset`, `Loading`, `Complete`), inline `m_image_load_state`, and
  `Rare::image_load_generation` with accessors to track per-element load state
  and supersede stale queued tasks across mutations and adoptions.
- **`include/litebird/js/DomBindings.hpp`**,
  **`src/js/DomHtmlBindings.cpp`**,
  **`src/js/DomObserverBindings.cpp`**,
  **`src/js/DomNodeBindings.cpp`**,
  **`src/js/DomElementBindings.cpp`**,
  **`src/js/DomWindowBindings.cpp`**,
  **`src/layout/LayoutTree.cpp`**:
  - Wired `HTMLImageElement.prototype.complete` to `image_element_complete(el)`,
    which returns `true` for windowless or non-active documents and otherwise
    checks `el.image_load_state() != ImageLoadState::Loading`.
  - Kept `Document::m_animation_cache` populated and returned on subsequent
    `load_image_and_animation_for_element` calls when a prior `load_image_for_element`
    call (async image load or canvas `drawImage`) fetched a file/HTTP multi-frame
    GIF first (`verify-gif-animation`).
  - Tracked per-realm `WindowPart::available_images` (keyed by `"data|" + raw`
    for `data:` URLs and `cors_prefix + resolved_url` otherwise) and
    `WindowPart::delaying_image_loads` (traced by `WindowExotic::trace` and
    cleared in `attach_window`), updating `delaying_load_count` and calling
    `finish_window_load_if_ready` as loads settle or are superseded/adopted.
  - Hooked relevant attribute mutations (`src`, `srcset`, and CORS-state-changing
    `crossorigin` when `src`/`srcset` is present), parser connection (`note_connected`,
    synchronously decoding parser-inserted inline `data:` URLs so inline `<script>`
    and `DOMContentLoaded` see `complete === true` before async `load`), fragment
    parsing (`parse_fragment`, `set_inner_markup`), `adopt_node` (cancelling
    pending loads when leaving an active document and starting loads when
    entering one), and `clone_node` (starting an independent request on the
    clone after target document assignment).
  - Decoded via `load_image_for_element` (and `DocumentStyles::request_context`
    fallback for `srcset`-only URLs) on `EventLoop::post_task` with GC roots
    while preserving synchronous on-demand decode for existing canvas/layout
    callers.
- **`tests/suites/1250-an-images-complete-reflects-its-async-load-state.cpp`**:
  Added coverage for all 16 `pld` `complete` checks, synchronous vs
  asynchronous `src`/`srcset`/`crossOrigin` transitions, `available_images`
  hits and non-caching of broken URLs, present empty `src=""` vs
  `removeAttribute("src")`, rapid `src` superseding, HTML parse order through
  `window.onload`, all HTML fragment entry points vs inert `<template>`,
  `adoptNode`/`importNode`/`cloneNode`, and GC retention across collections.

## Verification

- `pld` (`tests/suites/1118` / `docs/tasks/1116` page, 209 lines vs Chromium
  158.0.0): `main 16` -> `0` (`mended 16, LOST 0`; 209/209 match).
- `pla` (`tests/canvas/1108-lander-pla.html` / `1108-lander-pla.js`, 454 lines
  vs Chromium 158.0.0): baseline `121` wrong -> `111` wrong (`mended 10, LOST 0`;
  every `complete` and `load`/`error` line matches Chromium 158, including
  `ATONCE` `complete === false`).
- Chromium 158 differential probes (`img_probe`, `img_probe7`, `img_probe8`,
  `img_probe9`): all `complete` values, event names, parse/load ordering
  (`inline` -> `DOMContentLoaded` -> `load`/`error` -> `window.onload`), empty
  `src=""` async `error`, `crossOrigin` CORS-state-change behavior, and
  `cloneNode`/`importNode`/`adoptNode` rules match Chromium 158.
- `make -j2 suite SUITE=tests/suites/1250-an-images-complete-reflects-its-async-load-state.cpp`
  and `make asan-suite SUITE=tests/suites/1250-an-images-complete-reflects-its-async-load-state.cpp`
  passed.
- `make -j2 test`, `make verify-gif-animation` (`42 checks, 0 failures`),
  `make dom-conformance` (`678/678`), `make wpt` (`9570/9824`, `0` unlisted),
  and `make verify-gc-stress` (`31/31` + `678/678`, `0` diffs) passed.

## Still open

Nothing for `complete` or task 1116. Remaining `pla` differences are unrelated
canvas/SVG features (`OffscreenCanvas`, SVG `<image>`, and returning `null` /
blank on loading image patterns rather than synchronous on-demand decode for
canvas `createPattern`/`drawImage`).
