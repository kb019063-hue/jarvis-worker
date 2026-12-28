# Finding 755 — the cascade answered a box length's `calc()` before anything named the block

**Phase:** [`docs/phases/755-the-box-length-calc-percentage-took-the-basis.md`](../phases/755-the-box-length-calc-percentage-took-the-basis.md)
**Task:** row 45 of the Open tasks table, [`docs/tasks/what-the-dom-corpus-cannot-ask.md`](../tasks/what-the-dom-corpus-cannot-ask.md)
**Follows:** [finding 199](../findings/199-a-calc-percentage-was-a-share-of-the-viewport.md), which resolved the two properties whose basis the cascade has and left this one open

## What was wrong

A percentage inside `calc()` is a share of what the property is measured
against, and for a box length that is the **containing block** (CSS 2.1
§10.3.7 and following). The engine answered it against the **viewport**:

```cpp
// src/css/StyleResolver.cpp, before
if (val.find('(') != std::string::npos) {
    val = resolve_calc_functions(val, m_viewport_width);
}
```

`resolve_calc_functions` replaces a `calc()`, `min()`, `max()` or `clamp()`
with a `px` number, so by the time the property branch ran there was no
percentage left and no way to know what it had been a share of. The number was
then stored in `ComputedStyle` and read as an ordinary length by about a
hundred places in the layout, which is why it survived: it was *plausibly*
wrong, and nothing downstream could tell.

| declaration | containing block | a browser | this engine, before |
| :--- | :--- | :--- | :--- |
| `width: calc(50% + 2px)` | 600px | 302px | half the **viewport** + 2px |
| `width: calc(100% - 40px)` | 600px | 560px | **760px** (the 800px viewport less 40) |
| `margin-left: calc(10% + 5px)` | 600px | 65px | half the viewport + 5px |
| `top: calc(10% + 4px)` | 200px tall | 24px | a tenth of the viewport + 4px |

Phase 195 had already found the same line and fixed the two properties whose
basis the cascade *does* have — `font-size` of the inherited size,
`line-height` of the element's own — and said so here in as many words: the
rest "still resolves against the viewport", and the fix is "a `calc()` that
keeps its percentage through to `LayoutBox::resolve_percentages`, the way a
bare percentage already does". That sentence is the whole of this finding.

## What the finding is

**A resolver that answers too early cannot see what it destroyed.** The
percentage was not lost by a wrong basis; it was lost by answering at all. The
cascade is the only place that reduces a `calc()` to a number, and for a box
length the number does not exist until layout names the block — so the honest
answer at that point is *half* an answer: the length part is known, the share
is not, and CSS Values 4 §10.1 says a `calc()` can carry both at once
(`calc(50% + 2px)` is a length **and** a percentage). The engine had one field
for the result and used it for both, which is why the share had to be dropped.

The fix is therefore not a better basis but a **later** one: keep the
percentage, store the length part beside it, and add the two where the block is
named. `ComputedStyle::calc_parts` carries the length part to
`LayoutBox::resolve_percentages`, which already resolved a bare percentage
against the containing block and now adds the length part to the share. A bare
percentage contributes nothing to the length, which is what it has always been
worth, so `calc(25%)` and `25%` land on the same number and no case has to
choose.

Two things made this cheap, and both were already in the tree:

- `LayoutBox::resolve_percentages` was already the place a percentage met its
  basis. Adding a field to what it reads is a change of one argument, not of
  the ~100 places that read the resolved fields as pixels — which is what
  finding 199 had feared, and what did not happen.
- The typed `calc()` evaluator already returned a `CalcTriple` of `px` and
  `percent`. Splitting a value is therefore a question the evaluator can
  answer, and the cascade only has to ask it.

## What is still open

- **The comparisons.** `min()`, `max()` and `clamp()` compare their operands,
  and comparing a percentage with a length needs the basis *before* the
  comparison can be made. Those still take the viewport, and the suite pins
  it. Fixing them means resolving the comparison in layout, which is a change
  to what `resolve_calc_functions` answers rather than to what it is given.
- **A table cell's own percentage pass.** `FloatTableLayout` computes a
  percentage cell width against the table's width (CSS 2.1 §17.5.2) and reads
  `width_percent` directly, so the length part of a `calc()` there is dropped.
  It is a second basis and wants its own measurement.
- **`getComputedStyle` reporting.** `width` and `height` still answer the
  `calc()` as text where a browser answers the used value. The box behind it
  is right now, so this is the last of the two resolvers disagreeing rather
  than the first — which is what finding 199 called the thing to keep an eye
  on.
