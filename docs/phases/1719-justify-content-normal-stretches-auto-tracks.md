# Phase 1719: `justify-content: normal` stretches auto tracks, `start` does not

[Finding 1719](../findings/1719-justify-content-start-stretched-like-normal.md).
The task is
[1661-justify-start-and-normal-share-one-value](../tasks/1661-justify-start-and-normal-share-one-value.md).

## What was wrong

`normal` and `start` were one enum value, `JustifyContent::FlexStart`,
and the grid's auto-track stretch (Grid §12.6) was gated on that
value. So `justify-content: start` stretched `auto` tracks exactly as
`normal` does, though Align 3 §10 says only `normal` stretches:
Chromium keeps an `auto auto` grid's tracks at 30px and 90px under
`start` (second item at x=30); the engine stretched them to 120px and
180px (second item at x=120).

## What changed

- **`JustifyContent::Normal`** (`StyleResolver.hpp`): a value of its
  own, and the property's initial value (it was `FlexStart`; computed
  style already answered "normal", so only layout could tell).
- **Parsing** (`StyleResolver.cpp`): `normal` reads as `Normal`;
  `flex-start`/`start`/`left` stay `FlexStart`. The `place-content`
  one-value fallback follows, so `place-content: stretch` still gets
  a stretching justify side.
- **Grid** (`LayoutBox.cpp`): the §12.6 stretch of auto maxima is
  gated on `Normal` alone.
- **Flex, unchanged**: `distribute_justify` reads `Normal` as
  `FlexStart`, including through the RTL flip, so every flex
  container lays out as it did.

## Measured

The new suite, `tests/suites/1719-justify-content-normal-stretches-auto-tracks.cpp`:
a 300px grid of `auto auto` with 30px and 90px items (Chromium 158's
answers) under `start` (second item x=30), `normal` (x=120, tracks
stretched 120/180), no declaration (x=120, the initial value),
`flex-start` (x=30), `place-content: start` (x=30) and
`place-content: stretch` (x=120); two flex rows under `normal` and
`start` pack identically (x=30) as before; computed `justifyContent`
reads `start`/`normal`/`normal`.

`make test` passes every suite (1,432 with this one added, plus the
114 cross-origin checks; under `MALLOC_ARENA_MAX=2` in this sandbox,
as before -- one timing suite, 906, tripped its budget once under
load at 210ms against 200ms allowed and passes at ~40ms alone);
`make js-conformance` 1202/1203, `make dom-conformance` 678/678,
`make wasm-conformance` 1226/1236 (10 listed, 0 unlisted) and
`make wpt` 19863/20837 (974 listed, 0 unlisted) are unchanged in
kind.
