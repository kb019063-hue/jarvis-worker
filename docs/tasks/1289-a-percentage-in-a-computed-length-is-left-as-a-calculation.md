# A percentage in a computed length is left as a calculation where Chromium resolves it against the containing block

Found by Phase 1289 ([phase](../phases/1289-abs-and-sign-fold-in-a-calculation.md),
[finding](../findings/1289-abs-and-sign-were-echoed-as-written.md)) while giving
`abs()` and `sign()` their folded echo. The engine resolves a length's
`calc()`/`min()`/`max()`/`clamp()`/`abs()`/`sign()` to pixels when nothing in it
is a percentage, and answers the declaration's text when something is — the
comment there says the basis "is not here". Chromium 158 has the containing
block and resolves it:

| declaration | this engine | Chromium 158.0.0 |
| --- | --- | --- |
| `margin-left: min(1px, 10%)` | `min(1px, 10%)` | `1px` |
| `margin-left: max(10%, 5px)` | `max(10%, 5px)` | `78.3906px` |
| `margin-left: calc(abs(-10%))` | `abs(-10%)` | `78.3906px` |
| `margin-left: calc(min(10%, 5px))` | `min(10%, 5px)` | `5px` |
| `margin-left: calc(max(10%, 5px))` | `max(10%, 5px)` | `78.3906px` |
| `margin-left: calc(abs(50%))` | `abs(50%)` | `392px` |
| `margin-left: calc(50% + 1px)` | `calc(50% + 1px)` | `392.3906px` |

The body is 784px wide in the probe page, so 10% is 78.3906px and 50% is 392px.

The same shape, found in the same phase: **a container unit's computed value**
is left as written too. `calc(20cqw)` reads back `calc(20cqw)` here and
`160px` in Chromium 158 (a page 800px wide), and
`calc(10px + (5px * sign(20cqw - 10px)))` reads back as itself here and
`15px` there. The `cqw` unit was taken by this phase (`folded_unit` knows the
container units now, and the declarations stand); resolving it wants the
container's width, which is the basis this row is about.

**Measure first**: which properties resolve a percentage against the containing
block's width and which against its height (`margin-top: 10%` is of the
*width*, CSS 2.1 §8.3), what a shrink-to-fit or a floating parent gives, what
`calc(50%)` reads as on an element whose containing block is not laid out, and
what the two references answer for the same values on `width` (where a
percentage is of the containing block's width and `auto` is not the answer).

This is a computed-value lane, so `diff-computed` and `make diff-values` are the
checks that matter, not only a suite.

## Files

`src/js/DomStyleBindings.cpp` (the length resolver that answers `value` when a
percentage is in the calculation)
