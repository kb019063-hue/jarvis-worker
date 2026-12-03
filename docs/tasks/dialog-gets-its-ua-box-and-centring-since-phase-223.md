# `<dialog>` gets its UA box and centring since Phase 223

**`<dialog>` gets its UA box and centring since Phase 223** (`docs/phases/223-the-dialog-that-was-never-given-a-box.md`, finding 227): the UA sheet now carries HTML §Rendering 15.3.3's own dialog rule — `border: solid` (3px), `padding: 1em`, a background, and `width`/`height: fit-content` with `margin: auto` — and `:modal`, a real pseudo-class answered from the document's modal-dialog pointer, switches it to `position: fixed` with both block insets, so an open `showModal()` dialog is centred on both axes over the backdrop the painter already drew. Measured on the row's own oracle (holdout-01 H3's open frame): border 0px→3px solid black, padding 0px→16px, background transparent→white, placement in-flow top-left→fixed centred; the page behind it was already `(229,229,229)` and still is. Getting there needed three shorthands repaired (`border: solid` emitted no width, `inset` was accepted and dropped, out-of-flow auto margins were never solved).

**Phase 281** ([`docs/phases/281-fit-content-uses-max-content.md`](docs/phases/281-fit-content-uses-max-content.md), finding 286) fixes the missing max-content measurement: `width: fit-content` and CSS 2.1 shrink-to-fit now use `min(max-content, max(min-content, available))`, with text measured by the active font. On the byte-identical H3 open-frame oracle, the dialog is now 166.6×94px (border box; CSS width 128.6px), and the full-frame RGBA mismatch fell from 36,424 to 24,300 of 480,000 pixels. The remaining width gap includes the native `<select>`, which still has zero intrinsic width and no painted control.

**Phase 389** ([`docs/phases/389-modal-dialog-overflow-clips-content.md`](docs/phases/389-modal-dialog-overflow-clips-content.md), finding 389) adds HTML §Rendering 15.3.3's `overflow: auto` to `dialog:modal`. `paint_atom` emits chrome before the padding-box clip, so the dialog border and background stay visible while overflowing contents are clipped; scrollbar painting and scroll offsets remain unimplemented.

**Still open:** `::backdrop` is not author-addressable (the colour lives in the painter); the native `<select>` still paints nothing

## Files

`src/css/StyleResolver.cpp` (UA sheet + shorthands), `src/dom/Selector.cpp`, `src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`, `include/litebird/layout/LayoutBox.hpp`, `include/litebird/css/StyleResolver.hpp`, `tests/suites/281-fit-content-uses-max-content.cpp`

## Described in

holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`); [Phase 281](docs/phases/281-fit-content-uses-max-content.md) / [finding 286](docs/findings/286-fit-content-used-min-content.md); HTML §Rendering 15.3.3; `oracle-frames/H3-ref-open.png`

## Note

Phase 281's sizing fix is measured in the same H3 frame: CSS width 128.6px, border box 166.6×94px versus Chromium's 255.7px CSS width and 293.7×111px border box; RGBA mismatch 36,424 → 24,300 pixels. The remaining width gap is the unpainted, zero-width native `<select>`; Phase 389 uses the existing padding-box clip after chrome, with scrollbar painting and scrolling still out of scope
