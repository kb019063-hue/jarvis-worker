# Finding 1043: offscreen paint mirrors were not restored

## What was wrong

`CanvasRenderingContext2D::restore()` already restored native gradient and
pattern payloads, including their JS object identities. An offscreen
context's own `fillStyle`/`strokeStyle` properties still held colours written
inside the saved state, and those properties took precedence over native
live getters. Native pixels alone did not expose the wrong answer.

## What changed

The offscreen binding now saves traced JS mirror values alongside successful
native pushes and restores existing engine mirrors without invoking setters.
Empty restores do nothing; native depth governs stack cap/reset boundaries.
Author-defined own properties and deleted slots are not overwritten. Width
and height reset clear mirror frames with the native stack. The existing
HTML helper stays unchanged: naively reusing it caused seven independently
observed regressions in alpha paints and author shadows, now recorded as a
[separate task](../tasks/1043-html-restore-rewrites-colours-and-own-shadows.md).

## Landing receiver return

A second independent Junco page found five LOST readbacks: borrowed restore
and four invalid receivers updated the captured context, not the receiver.
Main's stale mirror had been coincidentally correct. Repair `f540cbd8e` checks
and uses the actual offscreen receiver for both methods, carries no captured
construction context, and throws on invalid receivers before touching state.
The new native assertion genuinely fails returned source and passes repaired
source. Exact independent reruns give 385/24 mended/zero LOST and 169/17
mended/zero LOST. The own 369-answer/whole-PNG trial still has zero LOST.

## Verification

See [Phase 1043](../phases/1043-offscreen-restores-its-paint.md) for commands,
rejected cuts, the landing return and exact logs. Repaired `f540cbd8e` passes
its native and canonical focused sanitizer suites, all 960 native suites and
114 cross-origin checks, required broad gates, strict 119-page regression
pixels, surrounding jsdom controls and exclusive seven-lane fuzz.

Independent Junco pages: 385 lines /24 mended/zero LOST and 169 lines /17
mended/zero LOST. Own fixture: 369 lines /16 mended/zero LOST, one whole
800×600 screenshot exact Chromium (8192 mended pixels, not cases). Existing
ordinary mirror/descriptor/painting differences stay visible. Fresh isolated
costs: creation +3.08%, restore cycles +9.51%; main-copy drift −0.57%/−1.83%,
all RSS medians 34352 KiB. No speedup, floor change or tolerance is claimed.

## Still open

The separate HTML restore defects, ordinary offscreen colour/width/composite
mirrors and wider Canvas 2D completion remain open.
Factory/interfaces and the rasterizer were not changed; pre-existing raw
interpolation differences are not a restored-style fix.
