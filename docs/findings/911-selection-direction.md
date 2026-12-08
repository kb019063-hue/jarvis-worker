# Finding 911 — a backward selection needs its own direction

Before Phase 911, selection anchor and focus were always the range's ordered
start and end. Both references instead give the later base as anchor for a
backward selection; the range itself stays ordered. The change retains a
direction alongside the live Range and removes 171 of 632 disagreements in
the selection lane, leaving 461 due to the separate missing `extend()`.

Both references agree on the sampled base/extent, reset and tree-mutation
answers; they disagree when script mutates the selected Range. jsdom preserves
the backward anchor/focus, Chromium resets it forward; the Selection API draft
requires preserved direction. The implementation follows that for anchor and
focus, but its `direction` property currently reports `none` for a collapsed
range, as Chromium did in the probe, even where the draft preserves direction.
See `docs/phases/911-backwards-selection.md` for the reproducible measurement,
checks and remaining limitations.
