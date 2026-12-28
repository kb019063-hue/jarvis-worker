# Phase 663 — `text-underline-position` and `text-underline-offset`

Task: row 44 of the Open tasks table, the text-decoration row. Its open items
included "`text-underline-position`/`-offset` are unparsed". Finding 663.

## 1. What was wrong

```html
<span style="text-decoration:underline;text-underline-position:under">MM</span>
<span style="text-decoration:underline;text-underline-offset:10px">MM</span>
```

Both properties were absent from the parser's list of supported properties, so
every declaration of them was dropped before the cascade saw it. The underline
was always half a descent below the baseline, and the painter's comment said so.

## 2. The change

- **Parsing** (`src/css/CssParser.cpp`, `src/css/StyleResolver.cpp`).
  - `text-underline-position`: `auto`, or `from-font` / `under` with `left` /
    `right` in either order, at most one of each pair. `left` or `right` alone is
    `auto`. Anything else is refused and the previous value kept.
  - `text-underline-offset`: `auto`, a length, or a percentage/`em` of the
    element's own font size. A bare number is refused unless it is `0`. The length
    parser reads an unlabelled number as pixels, so the offset parser checks for a
    unit itself. (The thickness parser has the same reading and is not changed
    here; see section 5.)
- **Storage** (`include/litebird/css/StyleResolver.hpp`). `UnderlinePosition` and
  `UnderlineOffset` enums, and three fields on `ComputedStyle`. Both properties are
  inherited, so they are copied from the parent in `resolve_style` and in
  `inherited_only`. They are not part of `copy_text_decoration_from`, because the
  `text-decoration` shorthand does not reset them and `text-decoration: inherit`
  must not overwrite a value the element declared itself. The hash and
  `same_text_decoration` include the new fields, so two boxes whose lines differ
  are not merged or interned together.
- **Keywords.** `inherit` and `unset` take the parent's value (`m_inherit_parent`,
  as in Phase 633); `initial` is `auto`.
- **Painting** (`src/render/PaintCommand.cpp`, `emit_text_decoration`). The
  underline's zero position is `baseline + descent/2` for `auto` and `from-font`,
  as before, and `baseline + descent` for `under`. The offset is then added,
  positive downward: a length as is, a percentage or `em` multiplied by the
  element's font size. Overline and line-through are not moved.

## 3. Choices the spec leaves open, and what was done

- `from-font` is `auto` here. The spec says to use the face's underline metrics
  when present. This engine does not read the `post` table, so the value is
  parsed, stored, and painted as `auto`. The old comment that said every face's
  `post` table puts the line at half a descent was not checked and is removed.
- `auto` keeps the existing half-descent position. The spec requires it to be at
  or under the alphabetic baseline, which half a descent is.
- `under` is placed at the bottom of the descent. The spec says "under the
  descenders", and does not give a distance. This is the closest reading the
  engine's metrics allow. It is not compared with another browser's pixels.
- `left` and `right` are accepted and mean `auto`, which is what they mean in a
  horizontal writing mode. Vertical writing modes do not reach the decoration
  painter, so they are not stored.

## 4. Verification

- `tests/suites/663-text-underline-position-offset.cpp`. Painted rectangles are
  compared with each other, so the test does not hard-code the face's metrics.
  The one metric it uses is the descent, from the painter's own
  `FontRenderer::em_ascent_descent` call. It checks: the position keywords and
  their refusals; the offset in px, em and percent (10px, 0.25em and 25% are the
  same); a negative offset; unitless `0` and a bare `10`; inheritance from a parent
  to a span with its own underline; explicit `inherit` and `unset`; that the
  `text-decoration` shorthand does not reset the position; and that an offset does
  not move an overline.
- **Mutation.** With the painter ignoring both the position and the offset (the
  underline back at half a descent), the suite fails at its `under` assertion. The source was restored
  afterwards.
- Unit suite, conformance and WPT: see the pull request for the figures.

## 5. What is still open

- `from-font` does not read the face's underline metrics.
- A decoration does not propagate from a block to its inline descendants, and
  adjacent fragments of one line get separate rectangles.
- `wavy` is sampled, not curved.
- Found while writing this phase, not fixed: `text-decoration-thickness` also
  accepts a bare number as pixels, which the spec does not allow. It is a new row
  of the table, not fixed here.
