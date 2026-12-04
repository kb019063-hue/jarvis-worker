# Finding 199 — a calc() percentage was a share of the viewport

Status: **resolved for `font-size` and `line-height` (Phase 195) and for every
box length (Phase 755); open for the comparisons.** Phase 195,
`docs/phases/195-a-percentage-of-what-the-declaration-began-with.md`; Phase
755, `docs/phases/755-the-box-length-calc-percentage-took-the-basis.md`.

## The finding

A percentage inside `calc()` is a share of what the property is measured
against. The resolver made every one of them a share of the **viewport**:

```cpp
// src/css/StyleResolver.cpp, before
if (val.find('(') != std::string::npos) {
    val = resolve_calc_functions(val, m_viewport_width);
}
```

`resolve_calc_functions` replaces each `calc()`, `min()`, `max()` and
`clamp()` by a `px` number, so by the time the property branch ran there was
no percentage left and no way to know what it had been a share of.

For most properties the basis is the containing block, which lives in layout —
so the number was wrong, but plausibly wrong, and the layout consumed it as an
ordinary length. For two properties the basis is in the cascade itself, and
there the number was wrong by a factor of the viewport:

| declaration | parent | a browser | this engine, before |
| :--- | :--- | :--- | :--- |
| `font-size: calc(50% + 2px)` | 20px | 12px | **402px** |
| `font-size: calc(50%)` | 20px | 10px | **400px** |
| `font-size: max(50%, 30px)` | 20px | 30px | **16px** (the fallback) |
| `line-height: calc(100% + 4px)` | 10px | 14px | **800px** |
| `line-height: max(100%, 20px)` | 10px | 20px | **800px** |

Two things made it survive. `getComputedStyle` answered the *right* value for
`font-size` — `DomStyleBindings` evaluated the same `calc()` against the
inherited size — so a page that only read the style saw nothing wrong, and the
box was wrong. And a `min()`/`max()`/`clamp()` was mis-resolved twice over:
`resolve_calc_functions` turned `max(50%, 30px)` into the number it would have
if every percentage were zero, which for `font-size` then failed the parse and
fell back to 16px.

## What was wrong, in one sentence

A declaration's percentages belong to the declaration — to the thing it is
measured against — and the resolver was answering for a thing it is not
measured against.

## The guard

The fix is a basis per property, not a global one:

- `font-size` percentages are of the **inherited** font size (Fonts 4 §2.4);
- `line-height` percentages are of the element's **own** font size (2.1
  §10.8.1);
- everything else keeps the viewport, because the right basis is not in the
  cascade at all. That is what remains open.

The reported values are fixed on the script side too, so the two resolvers
answer the same number: `line-height` with a percentage becomes a length
(it has the font size), and `min()`/`max()`/`clamp()` in a `font-size` go to
the typed evaluator with the percentage substituted first, because a
comparison needs two lengths.

## What a reader should take from it

1. A percentage is not a number until something is named to take a share of.
   `calc()` does not change that; it only hides the percentage inside an
   expression, where a resolver that answers too early cannot see it.
2. The engine had two resolvers that could disagree, and they did — over the
   same declaration, in opposite directions. A test that reads one of them
   cannot see the bug. The suite added here checks the answer against the box
   the layout built, and no case may report a font size its own line box
   contradicts.
3. The suite pins what is still wrong (`calc(100% - 40px)` in a 600px block
   lays out 760, the viewport less 40) so that fixing it is a change in one
   place rather than a mystery. **Phase 755 made that change**, and the
   assertion is the one that moved: it now expects 560, the block less 40.

## Resolved for the box lengths in Phase 755

The fix is the one this finding predicted, and it is in
[`docs/phases/755-the-box-length-calc-percentage-took-the-basis.md`](../phases/755-the-box-length-calc-percentage-took-the-basis.md)
and [finding 755](../findings/755-the-cascade-answered-a-box-length-before-the-block-was-named.md):
a `calc()` in one of the eighteen properties whose percentage is a share of
the containing block keeps that percentage, the cascade stores the length part
apart in `ComputedStyle::calc_parts`, and `LayoutBox::resolve_percentages`
adds the two where the block is named — the way a bare percentage already
does. The fear recorded here, that the ~100 places reading those fields as
pixels would have to be taught, did not come true: they read the *resolved*
fields, and `resolve_percentages` was already the place a percentage met its
basis, so what changed is one argument to two lambdas and a field beside them.

## Still open

- **The comparisons.** A `min()`, `max()` or `clamp()` comparing a percentage
  against a length in a box length still resolves against the viewport,
  because the comparison needs the basis before it can be made and the
  cascade has none. Fixing it means resolving the comparison in layout, which
  is a change to what `resolve_calc_functions` answers rather than to what it
  is given.
- **A table cell's own percentage pass.** `FloatTableLayout` computes a
  percentage cell width against the table's width (CSS 2.1 §17.5.2) and reads
  `width_percent` directly, so the length part of a `calc()` there is dropped.
- **The reported value.** `getComputedStyle`'s `width` and `height` still
  answer a `calc()` as text where a browser answers the used value. The box
  behind it is right now, which makes this the last of the two resolvers
  disagreeing rather than the first — the thing point 2 above was about.
