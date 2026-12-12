# Finding 1072 — The dense path of `splice` moved its holes from the wrong place and never wrote the length

- **Phase:** [1072 — `splice` on a dense array keeps its places](../phases/1072-splice-on-a-dense-array-keeps-its-places.md)
- **Task:** [`splice` on a dense array loses a place, a hole or its length](../tasks/1051-splice-on-a-dense-array-loses-a-place.md)
- **Date:** 2026-12-11

## Root cause

`Array.prototype.splice` takes its dense shortcut — moving the elements with a
vector erase and insert, and tracking the holes in a side bitmap beside them —
only when the receiver's element vector is its whole length. That shortcut
moved the hole bits from `start` by `delta` and cleared the removed range after,
and it returned without writing the receiver's `length`. Both are wrong.

**The hole shift.** The holes that move when a range is spliced are the ones at
and after `start + dropped`, by `delta` (the places inserted minus the places
dropped); the holes of the removed places `[start, start + dropped)` are
dropped. Shifting from `start` instead moves the removed places' holes too.
Growing, a removed place's hole is carried out of the range that is then cleared
and lands on an inserted item, where it hides it:

```js
var a = [1, , 3]; a.splice(1, 1, 'A', 'B');
// old: [1, 'A', <hole>, 3] — 'B' is lost under the hole that moved onto it
// Node: [1, 'A', 'B', 3]
```

Shrinking, a hole from above the removed range is brought down into the cleared
range, where the clear then erases it, turning a hole into a place:

```js
var b = [1, , 3, , 5]; b.splice(2, 1);
// old: 2 in b is true (a place holding undefined)
// Node: 2 in b is false (a hole)
```

The clear has to come first, so the shifted hole lands on a place that is meant
to be a hole, not on one the clear has already dropped.

**The missing length write.** The dense path built the species result and
returned. An array whose `length` is its element count was right by accident;
one whose `length` is its own entry — every array whose length named places
nothing was written to, since Phase 288 — kept the old length, so the vector and
the length disagreed and a later `push` wrote over a place `splice` had made:

```js
var d = [1, 2, 3]; d.length = 40; d[39] = 'last'; d.splice(39, 1, 'A', 'B');
// old: d.length is 40, with 'B' at index 40
// Node: d.length is 41
```

## The fix

In the dense branch of `splice`, the removed holes are cleared before the shift,
and the shift is taken from `start + dropped` instead of `start`. The receiver's
`length` is written as `length - dropped + inserted` through
`set_length_or_throw` — the same helper and the same value the standard's form
uses, so a read-only `length` is refused exactly as it is there.

## Bite proof

The suite holds the five programs above and two controls (a dense array with no
hole, and one whose hole is outside the removed range). With the hole shift put
back to `start`, and with the length write removed, the suite fails at its first
assertion — the controls confirm the no-hole and hole-outside-range cases were
not the ones that moved.
