# The style wrapper kept a block the attribute had lost

**Finding 1599.** After `e.style.zIndex = 'calc(1234567)'`, removing the `style` attribute and
restoring its public text (`z-index: calc(1.23457e+06)`), a second `e.style.zIndex =
'calc(1234567)'` on the same `e.style` object left the computed z-index at `1234570`. Chromium 158
answers `1234567`. A fresh element answered correctly in the engine: the fault needed a style
object that outlived the precise snapshot.

The reason is in `StyleState` (`src/js/DomStyleBindings.cpp`), which holds the `style` object's
parsed block with the text it came from:

- `load()` returned early whenever the attribute equalled the cached `source`. Removing and
  restoring the attribute dropped the precise snapshot of Phase 1473, so the cascade now reads the
  public `calc(1.23457e+06)`. The public text was the same as before, so the stale block, still
  holding `calc(1234567)`, was reused.
- The write compared the block's text before and after the set. Both held the precise value, so
  nothing was stored, and the public text was not rewritten. The cascade kept the rounded value.

Measured on `main` `786f5e2` against Chromium 158, with `tests/computed/1533-style-precision-control.js`
(13 answers, 3 disagreements):

| question | Chromium 158 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| `read CSSOM restore before ARIA` | 1234567 | 1234570 | 1234567 |
| `read ordinary ARIA attribute write` | 1234567 | 1234570 | 1234567 |
| `no-read ordinary ARIA attribute write` | 1234567 | 1234570 | 1234567 |

The fix keeps the text the cascade reads beside the cached block (`StyleState::cascade_source`),
and `load()` reloads when that text changed, as well as when the public text did. The block then
holds the rounded value, and the write sees the change of its entries and stores the precise text
again. Phase 1473's same-value behaviour is unchanged: its suite passes.
