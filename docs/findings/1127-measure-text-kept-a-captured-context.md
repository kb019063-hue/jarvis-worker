# Finding 1127: measureText kept a captured context

## Problem

The Phase 1019 TextMetrics result interface was already branded and readonly,
but each HTML/offscreen context still owned a newly allocated `measureText`
closure capturing its native context. Neither prototype exposed the operation.
Borrowing a method measured the original owner rather than its `this` value;
forged, inheriting and wrong-interface receivers could trigger authored string
conversion instead of throwing first. Prototype replacement/deletion did not
reach the instance, and a borrowed same-interface cross-realm call returned a
snapshot from the method's realm rather than the receiver's relevant realm.

## Repair and proof

Phase 1127 installs length-one shared operations on both context prototypes,
checks native context and the interface-specific owner slot before arity or
DOMString conversion, and invokes the unchanged native measurement routine.
A traced intrinsic TextMetrics prototype edge on each context supplies the
receiver's relevant result realm, including after its public prototype changes
or its native realm ends. The returned snapshot and retained operation do not
retain the measured context. Only the legacy bridge's own `measureText` property
is removed; renderer-only bridge consumers are unchanged.

The own native suite fails on main's own-property assertion, passes after the
repair, checks all twelve renderer numbers, GC/lifetime and completed classic
and module workers. The independent Chromium158/main/candidate page mends
38 of 151 readings with zero LOST. Two BigInt-literal parsing failures are
unchanged, not declared passes. The 634-answer historical TextMetrics page,
including 360 numeric renderer readings, is unchanged. Actual screenshots mend
12800 pixels with zero LOST; historical metric/gradient/pattern screenshots
stay exact. Reproduction, acceptance and measured costs are in the
[Phase 1127 write-up](../phases/1127-both-contexts-measure-text.md).

## Still open

Other context operations and setters remain on the parent task. General text
shaping/font discovery, browser numeric metric differences, BigInt syntax and
renderer changes are outside this bounded binding repair. No floor or prior
expectation was rewritten.
