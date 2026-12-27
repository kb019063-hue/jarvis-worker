# Phase 1465: a non-zero `letter-spacing` turns off the ligatures

The open half of [`docs/tasks/1320-the-rest-of-the-two-word-separations.md`](../tasks/1320-the-rest-of-the-two-word-separations.md),
"Ligature suppression is not measured", [finding 1465](../findings/1465-the-ligature-outlived-the-spacing.md).
CSS Text 3 §3.1, `letter-spacing`: *"When the effective spacing between two
characters is not zero (due to either justification or a non-zero value of
`letter-spacing`), user agents should not apply optional ligatures."*

## What was wrong

The shaper was told which ligatures the page asked for and nothing else: the
`letter-spacing` a page wrote reached the advance arithmetic and not the
question of whether a ligature glyph should exist at all. A ligature glyph
stands for two or more characters, so it took **one** letter space where the
browser puts one after each of the characters it stands for — and the ink was
a ligature where the browser's was two letters.

Measured on 27 December 2026 with `tools/watch/chrome.sh` (Chromium 158.0.0)
on `<span style="font:100px 'DejaVu Sans'">fi</span>`, an inline span's
`getBoundingClientRect().width`:

| declaration | Chromium | engine, before |
| :--- | ---: | ---: |
| `letter-spacing: normal` | 63 | 62.99 |
| `letter-spacing: 10px` | **83** | **72.99** |
| `letter-spacing: 10px; font-variant-ligatures: none` | 83 | 82.99 |

The last line was already right and says where the difference was: given
`font-variant-ligatures: none` the engine's spacing arithmetic is the
browser's, so the ligature was the whole of it — and `+10` where the browser
adds `+20` is the same fault seen through the width.

## The one accessor

`ComputedStyle::ligature_flags()` is the door every consumer of the shaper's
ligature bits already read — five sites in `src/render/PaintCommand.cpp` (the
document painter, the canvas, SVG text), `src/layout/FloatTableLayout.cpp`'s
measurement, and the measurement cache key. So the rule goes there:

```cpp
uint8_t ligature_flags() const {
    const uint8_t asked = static_cast<uint8_t>(
        (font_variant_ligatures | font_feature_lig_enable) & ~font_feature_lig_disable);
    if (letter_spacing_px != 0.0f) {
        return static_cast<uint8_t>(
            asked & ~(TrueTypeFont::kLigCommon | TrueTypeFont::kLigContextual |
                      TrueTypeFont::kLigDiscretionary | TrueTypeFont::kLigHistorical));
    }
    return asked;
}
```

The four bits are the **optional** groups — common (`liga`, `clig`),
contextual (`calt`), discretionary (`dlig`) and historical (`hlig`), which is
what Chromium 158 drops. Required ligatures (`rlig`) are not in this mask and
are not affected: a page that writes `letter-spacing` does not lose an Arabic
lam-alef. Because the answer is computed rather than stored, an element with
no spacing of its own inside a spaced parent asks for ligatures again, exactly
as the inheritance of the property says — and the computed style's hash
already carries `ligature_flags()`, so the measurement cache follows.

One measurement, two consequences: no ligature is made, so the characters are
their own glyphs, and the spacing that was always per character now stands on
each of them.

## What is measured

`tests/suites/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.cpp`
holds four doors of the same rule, on the CC0 fixture
`tests/font/977-space.ttf` (1000 upem; `A` 1000, `B` 1200, the `A B` ligature
1600) so the numbers are the font's and not the host's face:

1. The computed style: `letter_spacing_px` of `10`, `-2` and `0.5` asks for
   no optional ligature; `0` keeps what the page asked; a discretionary
   request from `font-feature-settings` is taken away by the spacing too; a
   page that asked for `none` still gets none.
2. The shaper: ligated and unspaced `AB` at 20px is `32`; the shape the old
   engine produced — the ligature kept and one spacing after it — is `42`;
   the flags the style now hands the shaper measure `64` (`20 + 24` and two
   spaces).
3. The line: a 20px inline-block over that face is `32` unspaced, `64` at
   `letter-spacing: 10px`, `64` at `10px` with `font-variant-ligatures: none`,
   and `44` with the ligature off and no spacing.
4. The browser: the `fi` page above reads `82.988` against Chromium's `83`,
   the hundredth being the face's own advance (`62.988` against `63` in the
   unspaced line too).

The suite fails on the pre-change tree at
`spaced.ligature_flags() == 0u`, which is the first assertion the rule makes.
`make -j2 test` **1268/1268**, `make reference-diff` 36 pages / 321 boxes with
0 disagreeing, `make render-conformance` 41/41 pages and the canvas harness
45016/45016, `check_docs` and `check_suites` clean.

## What is not this phase's

- **Canvas 2D's own `letterSpacing`** keeps the ligature for the same reason
  and counts `n - 1` spaces where Chromium 158 counts `n`: `ctx.font = '100px
  "DejaVu Sans"'` measures `fi` at 62.99 whatever `ctx.letterSpacing` says,
  and `abc` at `+20` where the browser has `+30`. Both halves are the canvas's
  rows, not CSS's.
- **Justification** is the standard's other door into the same rule; this
  engine justifies with the word spacing it has, so no optional ligature is
  dropped by it.
- The terminal grid still draws one character in one cell
  ([1320](../tasks/1320-the-rest-of-the-two-word-separations.md), "The
  terminal renderer keeps its grid").
