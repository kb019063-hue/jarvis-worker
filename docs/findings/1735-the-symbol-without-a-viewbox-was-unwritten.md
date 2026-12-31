# Finding 1735 — the symbol without a viewBox was unwritten, not unknown

**Severity:** none in the engine, and this finding says so in so many words.
It records the measurement Phase 1703 asked for: the percentage basis of a
stroke length inside a `<use>` instance of a `<symbol>` **with no `viewBox`**,
which no suite had pinned.

The arrangement:

```
<symbol id="sym"><rect x="10" y="10" width="4" height="4"/></symbol>
<use href="#sym" x="10" y="10" width="40" height="40"/>
```

SVG 2 §5.5 gives the instance's `width`/`height` to the symbol as its
viewport, and §7.10 resolves a percentage stroke length against the normalised
diagonal of the viewport the element draws in. With no `viewBox` there is no
scaling: the children draw in 40×40, 1:1, whose diagonal is 40, and
`stroke-width: 50%` is 20 units — device [10, 34] in a 120×80 root viewport.

What the engine answered:

- **Before [Phase 1703](../phases/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md)**,
  the cascade walked the DOM to the nearest `<svg>` and found the root: 101.823
  diagonal, a 50.91-unit stroke, a band from device -0.5 to 44.5. Wrong at the
  scale of the whole viewport.
- **After it**, `render_element` hands the cascade the viewport it is painting
  into, and at a symbol instance's children that is the instance's
  `width`/`height` — `sym_ref_w`/`sym_ref_h`, which the painter has set from
  the `<use>` since before either phase. So the rule answers correctly with no
  further change, and the **attribute** door, which was handed `ref_size` all
  along, agrees with the stylesheet door pixel for pixel.

The honest sentence is therefore "the fix was Phase 1703's; what was missing
was the proof". It is also what pull request #1734 found in the same lot, and
earlier in it — so the task's "Still open" note and the `AGENTS.md` row are
closed by that phase, not this one, and this one keeps to the proof. The proof is
`tests/suites/1735-a-symbol-without-a-viewbox-takes-the-instances-user-space.cpp`
— five documents including a non-uniform 60×40 instance (50.99 diagonal, still
1:1) and a `<use>` with no `width`/`height` at all (the parent's 120×80, which
a zero-size answer would paint nothing of). The suite fails when the painter's
basis is withheld, which is the arrangement as it stood before Phase 1703.

Left open and said in the phase: the **clip** to a symbol instance's viewport,
which `overflow: hidden` makes the initial value and which this suite does not
ask — the basis is right, the cutting is another question.
