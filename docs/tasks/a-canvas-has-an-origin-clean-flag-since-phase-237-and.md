# A canvas has an origin-clean flag since Phase 237, and `drawImage` is what can taint it.

**A canvas has an origin-clean flag since Phase 237, and `drawImage` is what can taint it.** `HTMLCanvasElement.toDataURL()` (Phase 144) hands a script every pixel the canvas holds, which the standard allows only while the bitmap is origin-clean (HTML §4.12.5.1). The row used to say the flag had "no input" because `drawImage`, `ImageBitmap`/`createImageBitmap` and `Response.arrayBuffer()` did not exist; two of those had since landed, and the input it had not considered was `<img>` — the renderer was already fetching and decoding image pixels under a CORS-aware request context and recording whether the response crossed an origin.

**Phase 237** (`docs/phases/237-the-canvas-that-drew-a-cross-origin-image.md`, finding 241) binds `drawImage` (3-, 5- and 9-argument forms, sources: canvas, `ImageBitmap`, decoded `<img>`) and writes the flag the row refused to fake: drawing a source that is not CORS-same-origin clears it, `toDataURL()` then throws `SecurityError`, and setting `width`/`height` gives the canvas a new bitmap and with it a clean flag. The origin is carried fetch → element (`Element::m_image_source_cross_origin`, set once by `load_image_for_element` from `ResourceResponse::cross_origin`) → `ImageBitmap` → destination, so a tainted canvas cannot be laundered through a bitmap. Two bugs came out with it: `createImageBitmap(canvas)` built a bitmap of zeroed pixels instead of copying the canvas, and nothing connected the decoded cross-origin pixels to the serializer. The suite serves one PNG from two origin roots and requires **opposite** answers on the two pages — `SecurityError` from the cross-origin one, real pixels from the same-origin one — because a flag that is always true and a flag that is never true both pass a single-page test; both were injected and both fail it.

**Phase 262** (`docs/phases/262-the-canvas-makes-its-blob.md`, finding 266) then added the second door: `HTMLCanvasElement.toBlob(callback, type, quality)` serializes the same bitmap into a `Blob` (`image/png` only, like `toDataURL()`), throws `SecurityError` synchronously on an unclean bitmap, fires the callback in its own task with `null` whenever the encoding fails, and `TypeError` for a missing or non-callable callback. The Phase 153 write-up and finding 158 describe a landing that was not in the tree (no binding, no `canvas_to_blob_is_the_png_it_painted` suite) and are left as written; 262 is the one that landed.

**Still open:** `drawImage` of an `<img>` needs the layout pass to have decoded it, so a page that draws before layout gets a `TypeError` rather than an on-demand fetch; `createImageBitmap`'s crop/resize options and an `<img>`-to-`ImageBitmap` path; and `OffscreenCanvas` transfer.

## Files

`src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `src/js/DomWindowBindings.cpp`, `src/layout/LayoutTree.cpp`, `include/litebird/render/Canvas2D.hpp`, `include/litebird/dom/Element.hpp`, `include/litebird/js/ImageBitmap.hpp`, `tests/suites/237-the-canvas-that-drew-a-cross-origin-image.cpp`, `tests/suites/262-canvas-to-blob.cpp`

## Described in

`docs/phases/144-the-canvas-hands-back-its-png.md`, [Phase 237](docs/phases/237-the-canvas-that-drew-a-cross-origin-image.md), [finding 241](docs/findings/241-the-pixels-had-an-origin-and-nobody-asked.md), [Phase 262](docs/phases/262-the-canvas-makes-its-blob.md), [finding 266](docs/findings/266-the-canvas-could-not-export-a-blob.md)

## Note

The flag is not a follow-up to `drawImage`, it is part of it: adding `drawImage` without it would have created a real cross-origin read in one commit. Any new pixel source must set the flag where it is decoded, not where it is serialized; both serializers (`toDataURL()`, `toBlob()`) must refuse the unclean bitmap
