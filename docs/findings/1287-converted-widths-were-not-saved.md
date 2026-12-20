# Finding 1287 — converted offscreen widths were not saved in the mirror

`OffscreenCanvasRenderingContext2D.save()` only copied its width mirror when
the mirror was already a number. A numeric string or boolean could set the
native width, but restore left the intervening mirror value in place. Chromium
instead reads the restored numeric width.

Phase 1287 records the native width for primitive values when numeric
conversion and native state agree. The independent browser comparison has
582 readings, 143 mended and no losses; the older canvas regression pages add
3,104 readings, 20 mended and no losses. See
[the phase](../phases/1287-offscreen-restores-converted-widths.md) for the
controls, reproduction and remaining assignment and conversion gaps.
