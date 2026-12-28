# Finding 1465 — the ligature outlived the spacing

- **Phase:** [1465 — a non-zero `letter-spacing` turns off the ligatures](../phases/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.md)
- **Suite:** `tests/suites/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.cpp`
- **Task:** [`1320-the-rest-of-the-two-word-separations.md`](../tasks/1320-the-rest-of-the-two-word-separations.md), "Ligature suppression is not measured"
- **Date:** 2026-12-27

## What a page saw

```html
<span id=a style="font:100px 'DejaVu Sans'">fi</span>
<span id=b style="font:100px 'DejaVu Sans'; letter-spacing:10px">fi</span>
```

Chromium 158.0.0, `getBoundingClientRect().width`: `63` and `83`. The engine:
`62.988` and **`72.988`**. With `font-variant-ligatures: none` on the second
span the engine already answered `82.988`, so its spacing arithmetic was the
browser's — the ligature was not, and it took one of the two spaces.

## Why

`ComputedStyle::ligature_flags()` answered only what `font-variant-ligatures`
and `font-feature-settings` asked for. `letter-spacing` reached the advance
(`apply_char_spacing`, Phase 1320) but never the shaper's question whether to
make a ligature, so an `fi` stayed one glyph and took one spacing instead of
`f` and `i` taking one each. CSS Text 3 §3.1 asks for the opposite: when the
effective spacing between two characters is not zero, optional ligatures are
not applied.

## What the rule is

A non-zero `letter-spacing` clears the four optional bits — common,
contextual, discretionary, historical — and leaves `rlig` alone. Zero spacing
keeps what the page asked for, and a `font-variant-ligatures: none` inside a
spaced parent stays `none`.

Measured on `tests/font/977-space.ttf` (1000 upem; `A` 1000, `B` 1200, the
`A B` ligature 1600), 20px text: `32` ligated and unspaced, `42` for the old
shape (ligature, then one spacing), `64` for two glyphs and two spaces — and
`64` is what the browser's `+20` says.

## What stays open

Canvas 2D's `letterSpacing` keeps its ligature and counts `n - 1` spaces where
the browser counts `n` (`fi` unchanged at 62.99, `abc` `+20` against `+30`);
justification is the standard's other door and this engine's justify changes
word spacing only; the terminal grid is unchanged.
