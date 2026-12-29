# Finding 1680: The oracle measured the clears and not the drawing

The pixel oracle has been one of this repository's best pieces of engineering
since Phase 120: a PNG reader written from the specification so the engine
cannot grade its own writer, pages that state what a region must look like, and
a strict rule about known failures. What it measured of canvas 2D, though, was
one page filling a rectangle green — the "clears" that `ROADMAP.md` row 8 named.
Everything else a canvas can do was, in oracle terms, invisible.

That is the same failure mode as a stale task row: the measurement instrument
existed and was trusted, so nobody looked at *what* it covered. A row in the
roadmap said it out loud — "not full visual comparisons" — and it still took
reading the corpus to see that thirty-seven assertions of ordinary drawing were
missing.

Two things this phase learned the hard way, and both are worth keeping:

- **Write the expectation from the standard, then let the harness disagree.**
  Two of the first three pages failed against expectations written from the
  spec and *wrong* — a hard-stop gradient's boundary landing between pixels, and
  `copy` compositing over the whole clip instead of the source rectangle. The
  engine was right both times. An oracle that had been "recorded from the
  engine" would have frozen my mistakes into the corpus instead.
- **Assert only what is exact.** Every point in these pages is one the
  operation covers wholly. Anti-aliasing, `globalAlpha` rounding and glyph
  shape are deliberately *not* asserted: pinning a blend at 127 or 128 pins
  the engine's arithmetic rather than the standard's, and a tolerance model is
  a different piece of work. What is left out is written in the task file
  rather than left to be discovered.

Phase [1680](../phases/1680-canvas-2d-drawing-in-the-pixel-oracle.md) is the
corpus; `docs/tasks/1680-canvas-2d-has-its-own-pixels-in-the-oracle.md` is what
is still unmeasured.
