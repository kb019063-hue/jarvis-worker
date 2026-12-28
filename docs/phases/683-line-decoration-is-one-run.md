# Phase 683 — a line's text decoration is one run across its fragments

Task: row 44 of the Open tasks table, "All three `text-decoration` lines are
painted since Phase 217". Phase 681 claimed the open piece that propagates a
block's decoration to its inline children, so this pull request takes the other
open piece of the row: adjacent fragments of one line get separate rectangles,
and the decoration stops at each space. Finding 683.

## 1. What was wrong

```html
<span style="text-decoration:underline">AB</span><span style="text-decoration:underline">CD</span>
<span style="text-decoration:underline dashed">MM</span><span style="text-decoration:underline dashed">NN</span>
```

The painter's inline loop emitted one decoration per fragment, from that
fragment's own rectangle. Two adjacent fragments of one decoration gave two
rectangles, and a space fragment was skipped with `continue` before the
decoration was reached, so the line broke at every space inside a decorated
span. The dashes of the second span started again at its left edge.

## 2. The change

`src/render/PaintCommand.cpp`, in the anonymous namespace before `emit_contents`:

- `LineDecorationRun` holds the run that is open on the current line. Each
  fragment of the loop is passed to `visit` before anything else is done with it.
- A fragment is a candidate when it is not an atomic inline, is visible, and its
  style has a decoration. A candidate that does not continue the open run closes
  it and, unless it is a space, starts a new one.
- A candidate continues the run when its decoration agrees with the run's in
  every longhand, its decoration colour and its font (size, weight, family,
  style) agree, it is on the same line (same `y`), and it begins within half a
  pixel of where the run last ended.
- A space extends the run but does not move its content end, so leading spacing
  is not decorated and trailing spacing is cut off once no content follows it.
- `flush` draws the run as one `emit_text_decoration` call from the first
  content to the last. It is called when a non-continuing fragment arrives and
  at the end of each line, so the decoration is drawn before anything that comes
  after the run.
- The per-fragment call in the loop is removed. Nothing else in the painter
  changes; the thickness, position, style and colour rules are those of Phase 611
  and Phase 663.

A run takes the first fragment's style, which is the same decoration, colour and
font as the rest. A run therefore has one thickness, one dash length and one
phase, measured from its first content.

## 3. Choices the spec leaves open, and what was done

- **Spaces between two decorated elements of an undecorated parent are not
  decorated.** Such a space belongs to the parent, and CSS Text Decoration 4 §2
  draws a line only across the text of the decorating box. The gap stays. The
  test does not put a space between two spans of an undecorated `<div>`; it puts
  the space inside the first span.
- **Runs need the same font.** The underline's position comes from the decorating
  box's metrics, and two fragments of different sizes would give two positions in
  one rectangle. Such fragments stay in separate runs, as before.
- **A dashed or wavy pattern is measured from the run's first content**, not from
  each fragment. This is the reading that makes the pattern continuous.

## 4. Verification

- `tests/suites/683-line-decoration-is-one-run.cpp`. Painted rectangles are
  compared with each other, so the test does not depend on the face's metrics.
  It checks: a contiguous span pair with the space inside the first span is one
  rectangle with the extent of the single span; a dashed pair produces the same
  dashes as the single span; a change of decoration, of colour, or of the
  decoration colour cuts the run; an undecorated fragment, an atomic inline, and
  a hidden fragment each cut the run; trailing spacing does not widen it.
- **Mutation.** With `continues` returning `false` (every fragment its own run,
  the old behaviour), the suite fails at its first assertion, `one.size() == 1`.
  The source was restored afterwards and the suite passes.
- `make -j2 test`: 701 engine test suites passed.
- `make render-conformance`: exit 0. Reftests 73 of 75 match, the 2 others are
  recorded with a reason; 41 of 41 match; canvas toDataURL 45016 of 45016.
- `make wpt`: 9570 of 9824 subtests pass, unchanged.
- `make -j2 asan-build`, then `make -j2 asan-suite SUITE=tests/suites/683-line-decoration-is-one-run.cpp`: passes, no sanitizer report.

## 5. What is still open

- Block-to-inline propagation was still open when Phase 683 was written and
  merged; Phase 681 now resolves it. For descendants whose own fragment style
  has no decoration, Phase 681 currently emits the block origin per text
  fragment rather than folding that origin into this line-run mechanism.
- `wavy` is sampled in 1px columns, not curved.
- Found in passing and not fixed: a whitespace-only text node between two inline
  elements of a block is dropped by `LayoutTree.cpp`, so
  `<p><b>Hello</b> <i>world</i></p>` lays out with no space. It is a separate
  task, described in finding 683.
