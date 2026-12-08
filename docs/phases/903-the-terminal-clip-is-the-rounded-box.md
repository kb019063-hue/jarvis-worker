# Phase 903 — the terminal's clip is the rounded box, not its rectangle

**Finding:** [`docs/findings/903-a-rounded-clip-was-a-rectangle-to-the-cells.md`](../findings/903-a-rounded-clip-was-a-rectangle-to-the-cells.md)

`PushClipCommand` has carried a `border_radius` since finding 156, and the
bitmap renderer has honoured it since the same finding: `clip_coverage` asks
the signed distance of every pixel and keeps a fraction of coverage, which is
what makes an `overflow: hidden` box with `border-radius` clip to its curve.
The terminal renderer never read the field. Its clip stack was a
`std::vector<Rect>`, and `inside_clip` answered the bounding rectangle alone,
so the corner cells a browser clips away were painted in the terminal — one
display list, two answers. The task row has said so since Phase 183: "cell-origin
rather than pixel clipping, rounded corners, and shadow blur" were the three
clauses left open, and this phase takes the middle one.

## What changed

- `include/litebird/render/TerminalRenderer.hpp`: the clip stack becomes a
  `std::vector<ClipRegion>`, a rectangle with the radius the command named.
  `inside_clip`'s contract is written down where it is declared: a cell is
  whole or absent, so it is asked whether any of its pixels would survive.
- `src/render/TerminalRenderer.cpp`: `PushClipCommand` maps the radius the
  way the bitmap path does (the rectangle is mapped to device space by the
  current transform, and the radius scales by the smaller axis ratio, so a
  scale of 2 makes a 16px corner a 32px one on the cells actually clipped).
  `inside_clip` keeps the rectangle test it always had and adds the curve:
  the cell's rectangle is clamped against the box inset by the radius, and
  the distance from that point to the cell is compared with the radius.
  Zero — any overlap with the straight edge or the corner's arc — is
  inside; a positive answer is the cell the curve takes whole.
- `tools/conformance/terminal_clipping_fixture.cpp`: two cases, drawn on the
  scale a terminal needs to show a corner at all (a cell is 10x20 pixels):
  `rounded_clip_corners` is the viewport clipped to a 200x200 box with an
  80px radius, and `rounded_clip_straight_edges` is the same box with no
  radius. The second is the control: it says the curve is the difference,
  and not the clipping.
- `tools/conformance/verify_terminal_clipping.py`: the two hand-specified
  grids, and the docstring's note on what the phase adds.
- `tests/suites/903-the-terminal-clips-to-the-rounded-box.cpp`: the same
  three displays through the renderer's public ANSI stream, plus a radius
  smaller than a cell (8px) which changes nothing on this grid.

## The measurement

The verifier compiles the fixture against the renderer named by `--source`,
so the pre-fix renderer is measurable, not remembered:

```
python3 tools/conformance/verify_terminal_clipping.py                       43/43
python3 tools/conformance/verify_terminal_clipping.py \
    --source /tmp/baseline/TerminalRenderer.cpp \
    --include-dir /tmp/baseline/include                                     41/43
```

The two that fail on the baseline are the new ones: `rounded_clip_corners`
reports three wrong cells — (0,0), (1,0) and (0,1), which the bounding
rectangle paints red where the curve keeps nothing — and the straight-edge
control passes on both, as it must. The suite is red on the baseline too
(`cell_background(rounded, col, row) != red` at the first corner cell) and
green on this tree.

## What the answer is, and what it is not

A terminal cell cannot show a fraction of coverage, so "does this cell
survive" had to be defined. The phase first asked the cell's centre, which is
what `inside_clip` did before (the cell's top-left corner point, generalized),
and the verifier caught it at once: a 70x90 box with a 40px radius drew as a
plain rectangle, because every cell centre in its corner happened to fall
inside the curve. The question that keeps the terminal honest with the pixels
is the pixels' own: *would any pixel of this cell have been kept?* That is the
cell-rectangle rule this phase implements, and it is why the fixture's boxes
are 200px wide — at 10x20-cell granularity a 20px radius lives entirely inside
one cell's corner and cannot be seen.

Still open on the row: cell-origin rather than pixel clipping (a cell is
painted whole even where only one of its pixels is — the same rule as above,
taken at the other end), and shadow blur, which a terminal approximates with
the bitmap painter's core alpha rather than a kernel.
