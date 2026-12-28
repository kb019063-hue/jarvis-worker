# Finding 1329 — the oblique angle was a keyword, and there was only one slant

`ROADMAP.md` Tier 1 row 1's "Still open" list named it plainly: "no
`oblique <angle>` (a fixed 14° synthetic slant is applied)". Both halves of
that sentence were one fault. `font-style` was three words — `normal`,
`italic`, `oblique` — so `oblique 10deg` was *no value of the property at all*:
the grammar dropped the declaration before the cascade saw it, `getComputedStyle`
answered `normal`, and `FontRenderer` sheared every synthesised oblique by a
constant because there was nothing else it could shear by.

```
font-style: oblique 10deg    here "normal", upright      Chromium 158 "oblique 10deg", sheared 10°
font-style: oblique 45deg    here "normal", 0.25 shear            "oblique 45deg", tan(45deg)
font-style: oblique 1rad     here "normal"                        "oblique 57.25deg"
```

## Two rules the standard does not spell out, and the browser does

CSS Fonts 4 §2.3 says the angle is a `<angle>` in `[-90deg, 90deg]` and that its
computed value is "the specified angle, clamped to the range". Chromium 158 does
something narrower and stranger, and it is what a page sees, so it is what was
built. Read whole from the browser before a line of code was written:

1. **The range is checked on the number as written, in whatever unit it was
   written.** `oblique 91deg`, `oblique 95grad` and `oblique 90.5grad` are
   refused; `oblique 1turn` and `oblique 1.1turn` — 396 degrees — are
   declarations, and compute to `90deg`. A unitless `0` or `10` is not an
   angle and is refused (`oblique 0` is not `oblique 0deg`), nor is `px`, `%`,
   or a second angle. The temptation to convert first and bound afterwards
   looks tidier and is a different browser.
2. **The computed value is degrees on a quarter-degree grid, truncated.**
   Convert to degrees, clamp to ±90, take `trunc(deg * 4) / 4`; a grid value of
   zero is `normal`. So `oblique 33.3deg` computes `33.25deg` and
   `oblique -12.34deg` computes `-12.25deg`, `0.5rad` is `28.5deg`, `1rad` is
   `57.25deg`, `90grad` is `81deg`, and `oblique 0.24deg` is upright again. The
   written spelling survives in the *specified* style — `oblique 3.14159265rad`
   reads back `oblique 3.14159rad`, `%.6g` and the unit it was written in — while
   the computed one is always degrees.

## What the fix had to touch, and the two faults it found

A value that is two words is not a keyword, so the property left the keyword
table for an angle parser shared by the grammar and the cascade
(`src/css/CssText.hpp`). The cascade then needed somewhere to keep the angle:
`font_style_oblique_stated` (was an angle written at all?) and
`font_style_oblique_deg` (the gridded value). Both must **inherit** with the
keyword and both must be **in the style's hash key** — two boxes that differ
only in their angle are drawn by different shears, and an interned style that
ignored the angle would hand one box's slant to the other. The suite caught
both: the child of an `oblique 30deg` paragraph resolved `stated=0 deg=14` while
`getComputedStyle` — a different path, reading the declarations again — said
`oblique 30deg`.

The `font` shorthand had a third fault. It emitted a `font-style` longhand only
when a token named one, so `font-style: oblique 45deg; font: 20px serif` kept
the oblique instead of resetting to `normal` — which is what a shorthand does to
the sub-properties it does not name, and what Chromium answers. Here the script
level already said `normal` while the cascade's own style still said `oblique`:
two answers to one declaration, which is why the suite asks both.

## The shear, and the constant that is not tan(14°)

`kSyntheticObliqueSkew` is **0.25** — px of run per px of height — and it is
*not* `tan(14deg)` (0.2493). It is the constant every synthesised oblique in this
engine was already drawn by, and it is kept, so a page that writes a bare
`oblique` or `italic` is pixel-identical to `main`: the skew is `0` for
`normal`, the constant when no angle was stated, and `tan(deg)` when one was.
Measured on the bitmap rather than trusted from the style — a 100px `sans-serif`
`H` has 73 rows of ink, and the run's left edge moves

| `font-style` | rows of ink | left edge, top → bottom | shear |
| :--- | ---: | :--- | ---: |
| `normal` | 73 | 11 → 11 | 0 |
| `oblique`, `italic` | 73 | 11 → 29 | 18/73 = **0.25** |
| `oblique 10deg` | 73 | 11 → 24 | 13/73 ≈ 0.18 = tan(10°) |
| `oblique 45deg` | 73 | 11 → 83 | 72/73 ≈ 0.99 = tan(45°) |

The suite asked the bitmap this question three times, and the runner refused
the first two: a *fraction* of the run's height (0.24–0.26) is a couple of
percent either way once every row is rounded to a whole pixel, and `skew * rows`
within a pixel and a bit is still a property of the face — how tall its ink is
and where its anti-aliasing starts — which the Ubuntu runner measures a pixel or
two from this sandbox. The check that holds on both asks the engine's own
proportions: the skew the `DrawText` command carries (exact, and the failure a
painter that reads the keyword and not the angle would produce), and then
whether two shears on the *same glyph* move its ink in the ratio of the shears
— `45deg` four times a bare `oblique`, `10deg` `tan(10deg)/0.25` of it. No face
and no rasteriser can change that, and the geometry is asked only of a run that
leans at all, since a host with no face draws its missing-glyph box through a
path with nothing to shear.

`--dump-paint` is not an oracle here: it prints the same six `DrawText` lines for
every `font-style` and carries no skew at all, so a paint that silently stopped
leaning would look correct. The pages are `/tmp/ob/slant.html` and
`/tmp/ob/bands.py`, which reads ink per row out of the PNG.

## What is still not

- **`@font-face { font-style: oblique 10deg }`** is read as a keyword by the
  descriptor grammar, so the angle of a face's own descriptor does not reach
  face selection (Chromium keeps it). It is
  [`docs/tasks/1329-a-font-face-oblique-descriptor-names-no-angle.md`](../tasks/1329-a-font-face-oblique-descriptor-names-no-angle.md).
- **Canvas 2D keeps its behaviour on purpose**: `ctx.font = "oblique 10deg 16px
  serif"` drops the angle and `ctx.font` reads back `16px serif`, which is what
  Chromium 158 does. A canvas that kept it would be the odd one out.

Checked with `make diff-computed` (2,646 answers, 0 disagreements),
`make diff-style-api` (4,340, 0), `make diff-declarations` (5,930, 0), the
oracle page read against Chromium 158.0.0 (71 readings, 0 disagreements,
**23 of them differing on `main` `9b08662`**), and
`tests/suites/1329-font-style-oblique-angle.cpp`.
