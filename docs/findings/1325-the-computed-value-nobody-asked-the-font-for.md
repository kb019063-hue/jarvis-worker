# Finding 1325: the computed value nobody asked the font for

**Date:** 2026-12-21
**Phase:** [`1325`](../phases/1325-font-stretch-selects-a-face.md)

`font-stretch` was implemented at every layer that reads or reports a value and
at none of the layers that choose a face. A page could declare it, inherit it,
reset it with the `font` shorthand, read it back out of `getComputedStyle` as
the percentage CSS Fonts 4 §2.2 defines — `condensed` was `75%` on the tree
before this phase, not `normal` — and every run of text was still measured and
painted in the family's *normal* width, because the one thing that picks a face
was handed a literal `5`.

The second half is what made the first half unfindable. A `@font-face` rule's
`font-stretch` descriptor was not parsed either, so a webfont had no way to say
how wide it was: `parse_font_face` read five descriptors and let the rest fall
through, and `FontRenderer`'s own comment recorded the consequence as a
placeholder — *"webfonts use the CSS descriptor default (normal) until that
descriptor is modeled"*. Every webfont in the engine was width class 5. A page
that served one family as three files — the standard's own technique for a
family with no variable font — got the file `pick_face` reached last, whatever
the cascade said.

## What was measured

Three faces patched out of `tests/font/661-first.ttf`: `OS/2.usWidthClass` 3, 5
and 7, one advance for every glyph (1300/1500/1700 units), so at 20 px two `X`s
are 26/30/34 px of advance and 52/60/68 px of text. The page registers all
three under one family with three `font-stretch` descriptors and asks for each
in turn.

| `font-stretch` on the element | Chromium 158.0.0 | before | after |
| :--- | ---: | ---: | ---: |
| `condensed` | 52 | **68** | 52 |
| `normal` | 60 | **68** | 60 |
| `expanded` | 68 | 68 | 68 |

`getComputedStyle(el).fontStretch` in the same page answered
`75%`/`100%`/`125%` in Chromium and in the engine **both before and after**.
That is the finding in one table: the value was right, the font was not asked.

The third row agreeing before the change is not health. It is the expanded file
having been registered last, which is the tie-break `pick_face` fell back on
when every face had the same width class — so a single-page probe would have
read 1 of 3 as a pass. Measured as a family of three widths, and against a
reference that picks per element, two of three were wrong.

## Why nothing had caught it

The engine's canvas path already did this correctly, and had since Phase 902:
`ctx.fontStretch` maps to a width class and `pick_face` has matched on
`OS/2.usWidthClass` for three phases. So the *matcher* was right, the *host
fonts* were described correctly, and a test that asked "does a width class
select a width face" passed. What was missing was the wire between the cascade
and the matcher, and the wire between a webfont's rule and its registry entry —
two one-line-ish omissions in the middle of a mechanism that worked at both
ends.

The other reason is the host. Every face installed here is width class 5
(`DejaVu Sans`, `Sans Bold`, `Mono`, `Mono Bold`, `Serif`, `Serif Bold`), so no
CSS declaration on this machine could have changed a pixel through
`font-stretch` until a page brought its own faces — and a page that brings its
own faces is a page whose `@font-face` descriptors were being dropped too. Each
half hid the other.

## What this finding does not claim

- It is not a claim that the engine now instantiates variable fonts. A
  `font-stretch: 50% 200%` descriptor makes one face eligible for every width,
  and what is drawn is the file's default instance; there is no `avar`, `HVAR`
  or user-space coordinate, and the roadmap's CFF2-instancing row is still open.
- It is not a claim that percentages are matched continuously. They are snapped
  to the nine rungs for matching, as CSS Fonts 4's own face-selection algorithm
  is written to; `63%` and `62.5%` select the same face here, which a
  continuous axis would distinguish. What *is* claimed is the grammar: any
  non-negative percentage is a value, so `0%`, `30%` and `300%` are kept and
  select the end rungs — the first draft of this phase got that wrong in both
  halves, called the ladder's edges the grammar, and the landing session's
  trial sent it back with **LOST 1** and a descriptor bug for it. The write-up
  keeps the mistake because it is the kind a spec skim makes: the nine keywords
  look like a range and are nine points on an axis.
- It does not say the canvas path was wrong. `ctx.fontStretch` was and remains
  correct; this phase added the CSS half beside it and left the canvas half
  alone, including its own keyword-only parser.
- The first draft of this finding called six `Selection.modify` caret/line
  measurements Range metrics. They are not: Phase 1346 passes each fragment's
  font-width class through those measurements. `Range.getClientRects()` still
  returns `[]`, and `getBoundingClientRect()` returns an empty rect; they are
  stubs with no metrics to fix. That separate implementation task is
  [1346](../tasks/1346-range-rectangles-return-empty-geometry.md).
