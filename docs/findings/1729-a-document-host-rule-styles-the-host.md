# Finding 1729 — a document's `:host` rule styled the host element

A `:host` rule in a document's own stylesheet matches nothing in Chromium 158. The engine's
layout cascade matched it on every element with a shadow root. `--dump-paint` showed the host
painted `#090909` for `:host{color:rgb(9,9,9)}`, where Chromium paints black, and the
document's `:host::before` painted in the host's before box. `getComputedStyle` was already
black, so the paint and the computed style disagreed.

The defect is in the matcher's use of the document sheets, not in the shadow tree's own rules,
which are right in both orders. The fix skips a selector with a top-level `:host` pseudo-class
in the document sheets only, in the light-DOM candidate loop and in the pseudo-element path
(Phase 1729).

Not settled here: a shadow tree's own `:host::before`. Chromium generates it from the tree's
sheet; the engine does not generate it for the host. That is its own row.
