# Finding 1826 — a block box's static position across a vertical line

A block-level out-of-flow box takes its static position from the line it stands after. The engine
added the line's height to its y, the horizontal block axis, in every writing mode. In a vertical
mode the block axis runs across the line, so the box was placed at the line's x, below it, where
Chromium places it at the line's far side, at the top.

Measured by Chromium 158.0.8127.0 and the engine at `6fe8e8b`: `vertical-rl` x 250 against 270,
`vertical-lr` x 20 against 0, with y 0 in both. Horizontal and rtl agreed already.

The fix (Phase 1826) is in `docs/phases/1826-a-block-level-positioned-box-among-text-in-a-vertical-mode.md`.
