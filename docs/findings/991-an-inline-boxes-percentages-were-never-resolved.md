# Finding 991 — an inline box's percentages were never resolved, and its rectangle was its glyphs

Status: **closed** for the task's table (`docs/tasks/898-an-inline-box-takes-no-negative-and-no-percentage-margin.md`, row 130). What is left is a row of its own, named at the end.

## The measurement

The task file's own probe, run on `main` before this phase and again after it, in a
400px block with `font: 16px/20px monospace`:

```
before   a 0 9.63 | b 0 9.63 | c 20 9.63
after    a -20 9.63 | b 20 9.63 | c 0 29.63
```

`a` is `margin-left: -20px`, `b` is `margin-left: 5%`, `c` is `padding-left: 20px`.
Read as the task file reads them: the first is `left` and `width`, the second the
same, the third the same — and `c` moves from 20 to 0 because the number is the
span's *border box*, which now starts at the line's edge and is 20 wider.

The rectangle is measured twice more, because that is where the first attempt went
wrong: `padding-left: 5%` reads **29.63** and paints a 20px band, and
`padding-left: 20px; background: #ff0000` reads **29.63**, not 49.63 — the spacer
that carries a painted padding into the line must not be counted again in the union.

## What the fix is, in one sentence

Three lines of cause: `collect_items` reads an inline box's edges without any
`resolve_percentages` having run on it, so every percentage was the cascade's "-1,
no percentage"; the margin spacer refused anything not positive, so a negative margin
vanished; and the fragment a line box holds is the box's *content*, so a padding that
was not painted was not in the rectangle either.

## Why a test measures what it measures

The suite's first draft used ids and `document.getElementById` for its calibration
letter, and every case appended to the same body: after the first case,
`getElementById('cal')` still answered the calibration span from the *first* document
state, so all thirteen cases read one number. It failed with `39.265625` against `20`
on a tree the fix had already corrected — which is a test measuring its own bug, and
is why the suite now holds each element in a JS closure and asks it directly rather
than by id. The second draft failed on the tree with the fix in place: it counted the
painted padding spacer and the fragment's own edge both. The suite is trustworthy
because it failed those two ways, in that order, before it passed.

## The regression it nearly shipped, and how it is held

`padding-left: 20px; background: #ff0000` is the control: a painted padding pushes a
spacer into the line box, and a rectangle grown by the edges unconditionally would be
`letter + 40`. `LayoutTree` grows the fragment only when the box pushes no spacers —
the same `is_visible() && (background || border)` condition `collect_items` pushes
them under — so the two paths agree by construction rather than by a number two files
apart.

## Still open

`split_inline_box_around_blocks` (an `<a>` holding a `<div>`) unions lift-out rects
of their own, and a box broken across two lines unions a fragment per line; neither
has been measured against a padding yet, and both are written as a row of their own
in `AGENTS.md` under this one.
