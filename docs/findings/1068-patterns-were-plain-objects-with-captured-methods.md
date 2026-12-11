# Finding 1068 (WIP): patterns were plain objects with captured methods

## What was wrong

HTML canvas `createPattern` returned an object with an own closure capturing
its original native pattern. `CanvasPattern` was undefined, so prototype/tag /
instance checks and receiver borrowing were wrong. The method took a
nonstandard six-number matrix instead of the DOMMatrix2DInit dictionary.

## Current repair

The draft installs the realm-local nonconstructible interface and shared
receiver-checked method, retaining the existing native payload and snapshot.
Intrinsic host state keeps both clone paths nonserializable even after own
properties or the prototype are changed. Worker/global exposure is included.
Dictionary conversion and scalar saturation are local to the pattern binding;
no renderer changes have been made.

## Verification and rejection

Baseline `f5b9dbd` genuinely fails the new native constructor assertion.
Source `fdf1dde` passes the expanded suite and the full normal **979 suites +
114 cross-origin checks**. However, that does not establish browser parity.
The 188-line joined-row probe's **107 mended, zero LOST** concealed individual
pixel regressions. The finer committed 1531-line page reports **462 mended,
36 LOST**: shear boundaries and negative-infinite matrix sampling.

**The repair is not accepted, and the PR stays draft/WIP.** The losses must
be repaired or avoided without removing questions. A focused sanitizer compile
was stopped before completion, so no sanitizer pass is claimed. Broad gates,
strict PNGs, fuzz and costs are still pending.

Reproduction commands, the exact fixtures and the outstanding work are in
[Phase 1068](../phases/1068-canvas-patterns-have-their-interface.md).

## Still open

The 36 regressions block this change. Singular/NaN/shear/negative-limit pattern
sampling needs further analysis; source/repetition factories, missing offscreen
pattern factories and every other interface in the original task remain open.
The task has not been closed or its expectations weakened.
