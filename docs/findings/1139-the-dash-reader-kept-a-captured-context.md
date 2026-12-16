# Finding 1139: the dash reader kept a captured context

## Problem

`getLineDash` was a new native closure on every HTML/offscreen context, not an
operation on either context prototype. A borrowed operation read the captured
owner even when its receiver was another context, a plain object, an inheriting
object, a canvas element or the other interface. Prototype replacement/deletion
could not reach it. Native function construction was accepted and method names
were absent. A local operation borrowed for a foreign context returned a local
array rather than one from the receiver's relevant realm.

## Repair and evidence

Phase 1139 puts a shared writable/enumerable/configurable length-zero operation
on each prototype. It validates the native context plus the interface-specific
owner slot, ignores extra arguments without conversion, and copies the exact
existing native dash values into a fresh ordinary array. A traced intrinsic
Array prototype edge supplies the receiver's relevant result realm, including
after public prototype changes and native realm shutdown. The DOM association
removes only the old own dash reader; the renderer-only bridge is unchanged.

An independent Chromium158 probe established receiver-relevant arrays in both
borrowing directions; operation-realm TypeErrors remain operation-realm errors.
The own native suite fails on main and passes after repair, checking direct
native numeric equality, ordinary array descriptors/mutability/cloneability,
independence, lifetime/GC and completed classic/module workers. The independent
143-reading browser/main/candidate page mends 46 with zero LOST and all 30 dash
state readings unchanged. Four neighbouring pages and four historical PNGs are
unchanged; the new actual PNG mends 12800 pixels with no losses and retains its
original native dashed-stroke control band. Full reproduction and measured
costs are in [Phase 1139](../phases/1139-both-contexts-return-line-dashes.md).

## Still open

The setter and its sequence conversion, finite overflow admission, native
float representation, offsets, other context members and stroke rasterization
are not changed. The browser trial reports three existing differences rather
than hiding them: `setLineDash([1e40,2])` is ignored by native float overflow
instead of clamped, on both interfaces, and offscreen `reset` is absent.
These stay within the parent task's open setter/interface work. No floor or
prior expectation was rewritten.
