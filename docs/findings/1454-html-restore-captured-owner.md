# Finding 1454: HTML restore captured its construction owner

## What was wrong

HTML canvas drawing-state methods were closures tied to the context that
created them. `restore.call(other)` could restore the creator, invalid
receivers could mutate it, and own mirror properties hid the interface
prototype's live descriptors. Synchronizing those mirrors through script
properties could also reenter author code or replace restored native paint.

## What changed

Phase 1454 installs shared HTML prototype methods/accessors, validates the
actual receiver, and keeps only hidden readback values beside the native state
stack. Restore and reset synchronize that state without script setters or
owner captures. Author-owned own and prototype descriptors remain ordinary
JavaScript properties. Offscreen code is unchanged.

The Phase 1054 retained-method assertion now follows the existing shared-method
lifetime contract instead of requiring an opaque construction-owner edge.

## Verification

The focused native suites pass, including the new Phase 1454 receiver and
lifetime suite. The independent shadow-edge page matches Chromium on **103/103
answers**, with **49 mended and zero LOST**. The canonical Phase 1054 trial
reports **126 mended, zero LOST** on scripts and zero LOST on all 480000 PNG
pixels. The aligned receiver probe reports **14 mended, zero LOST**; remaining
own-key and object-predicate differences are recorded rather than waived. The
full ordinary native run passes 1251 suites plus 114 cross-origin checks, the
listed conformance/differential targets pass, and the focused Phase 1454
ASan/UBSan suite passes with `-j1`.

## Still open

General colour serialization, remaining object/interface shape differences and
other Canvas 2D completion work remain open. This finding does not close the
wider colour/readback task or claim a full sanitizer/conformance run.
