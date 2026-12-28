# A negative percentage was read as "no percentage", because the marker was a number it could hold

**Finding 892.** A box length keeps a percentage in a field of its own until
layout knows the containing block. The field's "no percentage" was `-1`, and
layout tested `percent < 0` to mean "none". A real `-5%` is stored as `-5`, which
is below zero, so layout took it for no percentage and lost the value.

```cpp
// LayoutBox.cpp, before
if (percent < 0.0f) return;        // "none" — and -5% is also < 0
```

**Origin.** Phase 18 (`05c3ba1e`, 8 November 2026, "Percentage lengths and real
overflow clipping") introduced both the `-1` sentinel and the `percent < 0` test,
and the parse write `*percent = length` that stores a negative share with no
check. The defect is in the choice of marker: any sentinel below zero is a value a
negative percentage can hold.

**The fix** is a marker no percentage can equal: `kNoPercent = -infinity`. A
parsed percentage is finite, so no real share collides with it. NaN was rejected
because `ComputedStyle` compares with `==`, and NaN is not equal to itself.

**Why the sign is the wrong test.** A negative share is valid for a margin and
not valid for a width, a height or a padding. The fix therefore keeps the value
and decides at use: a margin takes it, and a width, height, min/max or padding
clamps it to 0. A plain negative width or padding is refused at parse, as the
standard refuses a negative length.

**What the probes showed.** Before the fix, `width: calc(300px - 25%)` was `auto`
(the block's full 400px) and `margin-left: -5%` was 0. After it, the same
declarations give 200 and -20, and a `calc()` below zero clamps to 0. The
engine's computed style for these declarations was never wrong on its own; the
loss was in the layout read.

Task: `docs/tasks/873-a-negative-percentage-is-dropped.md`. Phase:
`docs/phases/892-a-negative-percentage-is-a-share.md`.
