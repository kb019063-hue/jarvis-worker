# Phase 720 — drawImage draws nothing for an unusable source

Finding 720. Row 53's item that was not the one it said: the row's "Still
open" described `drawImage` of an `<img>` before layout as a `TypeError`
"rather than an on-demand fetch" — but the on-demand fetch already answers
(the `<img>` branch reads `load_image_for_element`, which fetches and decodes
on demand; a draw before any layout pass paints the picture). What threw was
every *unusable* source: an `<img>` with no `src`, one whose fetch failed,
one whose bytes do not decode, an `ImageBitmap` that `close()` detached —
all four the same `TypeError` as a string argument.

## The two cases the standard separates

HTML §4.12.5.1's `drawImage` checks the usability of the image argument
before anything else, and it has two different answers. A value that is no
image source at all — a string, a number — is a `TypeError`. A source that
is the right kind and has no bitmap to give is "return, without drawing
anything": no exception, no taint, no pixel moved. The binding collapsed
both into one boolean, and the thrown answer swallowed the page's fallback
path — the common pattern of drawing a picture and skipping it if the draw
throws — because the standard says there is merely nothing to draw *yet*.

`draw_source_from` now answers three things instead of two:
`NotASource` (the thrown case), `Unusable` (the silent one — the four cases
above, plus a closed bitmap's `[[Detached]]`), and `Ready`. The unusable
draw skips the origin-clean step too, because that step is about pixels
that were drawn, and none were. `createPattern`, which shares the helper,
keeps its observable behavior exactly: the standard makes *it* answer
`null` for the same unusable sources, and its not-an-image source also
stayed `null`.

## What this phase did not do

The row's stale half is settled here rather than by pretending the fetch
was ever broken in this tree: the limitation Phase 237 wrote down
("needs the layout pass to have run") is out of date, and the tree's
history does not record which landing switched the `<img>` branch to the
on-demand loader (Phase 272 wired the same pixels into
`createImageBitmap` and named `drawImage` as the reader; the suite here
pins the on-demand draw as the control, so the row keeps it). Still open
on the row: `OffscreenCanvas` transfer.

## Verification

- **The suite**, `tests/suites/720-drawimage-draws-nothing-for-an-unusable-source.cpp`
  (new, one file, one `TEST`, no includes): the control is a usable image
  drawn *before any layout build*, which fetches on demand and paints the
  red pixel; then the four unusable sources — a 404, an element with no
  `src`, bytes that do not decode, a closed bitmap — each asserted to
  return without an exception, without moving the marker pixel, and without
  tainting (`toDataURL()` still answers); then the thrown cases that stay —
  a string argument and a two-argument call — and the empty source
  rectangle's long-standing silent return, pinned so this change cannot
  quietly disturb it.
- **Red check:** checking the base `src/js/DomHtmlBindings.cpp` out over the
  fix and rebuilding, the suite fails at the 404 draw — `err:TypeError`
  where the fix answers `ok`.
- **Floors:** `make test` exits 0 — 741 engine suites and 114 cross-origin
  checks; js conformance 1153/1158, DOM 678/678, WPT 9570/9824, test262
  15416/15686 — all at or above their floors, unchanged.
