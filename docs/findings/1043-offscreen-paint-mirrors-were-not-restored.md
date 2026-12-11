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

## Verification

See [Phase 1043](../phases/1043-offscreen-restores-its-paint.md) for the current
verification status and commands. Wider synchronization was rejected after
three right-by-coincidence regressions. Final bounded source passes native
and focused sanitizer suites; the independent trial mends 16/369 script
answers and 8192/480000 PNG pixels with zero LOST. All candidate PNG pixels
match Chromium. Broad checks and strict 119-page regression pixels pass;
exclusive seven-lane fuzz passes. Isolated main/copy/candidate costs show
+2.20% context creation (within copy variation) and +10.21% per restore-cycle
workload, with equal 34312 KiB peak-RSS medians; no speedup is claimed.
No expectation, floor or rendering tolerance is lowered.

## Still open

The separate HTML restore defects, ordinary offscreen colour/width/composite
mirrors and wider Canvas 2D completion remain open.
Factory/interfaces and the rasterizer were not changed; pre-existing raw
interpolation differences are not a restored-style fix.
