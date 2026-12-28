# Phase 1529: `textRendering: optimizeSpeed` drops the optional ligatures

Roadmap: Tier 1's font controls through Canvas 2D, row 93 of `AGENTS.md`'s open
tasks — [`docs/tasks/canvas-text-styles-exist-since-phase-417.md`](../tasks/canvas-text-styles-exist-since-phase-417.md),
its `optimizeSpeed` bullet. Finding:
[1529](../findings/1529-the-speed-setting-kept-the-ligature.md).

## What was wrong

SVG 2 §11.3's `optimizeSpeed` is "disable kerning and optional ligatures", and
Phase 717 gave the canvas the first half: an `auto` `fontKerning` follows
`textRendering`, so `AV` unkerns. The second half was never wired, and the row
recorded why it was thought not to be possible — "the canvas layer cannot gate
GSUB without breaking combining marks". That is true of `kLigNone`, the flag the
letter-spacing lane passes, and it is not true of the ligature bits: they name
feature *groups*.

- `kLigCommon` is `liga` and `clig` — the optional ones.
- `kLigContextual` is `calt`.
- Everything required — `rlig`, `ccmp`, the Arabic joining forms (`init`,
  `medi`, `fina`), the Hangul jamo features — is `kGsubFeatGlobal` and does not
  read these bits at all.

So the canvas had a flag that says exactly what `optimizeSpeed` means, and never
asked for it. On `tests/font/977-space.ttf` at 20px (`A` 1000, `B` 1200, the `AB`
ligature 1600 per 1000 em), Chromium 158.0.0 through `tools/watch/chrome.sh` on
28 December 2026, a 200×60 canvas with `fillText` at (10, 40):

| `textRendering` | Litebird before | Litebird after | Chromium 158 |
| :--- | ---: | ---: | ---: |
| `auto`, `AB` | 32 | 32 | 32 |
| `optimizeSpeed`, `AB` | **32** | **44** | **44** |
| `optimizeSpeed`, `AB` ink width | **18** | **28** | **28** |
| `optimizeLegibility`, `AB` | 32 | 32 | 32 |
| `geometricPrecision`, `AB` | 32 | 32 | 32 |
| `optimizeSpeed` + `fontKerning: normal`, `AB` | 32 | 44 | 44 |
| `optimizeSpeed` + `letterSpacing: 10px`, `AB` | 64 | 64 | 64 |
| `optimizeSpeed`, `A B` | 56 | 56 | 56 |
| `optimizeSpeed`, `A`, `B` | 20, 24 | 20, 24 | 20, 24 |
| `optimizeSpeed`, `مان` (20px `sans-serif`) | 31.494 | 31.494 | 31.494 |

44 is 20 + 24: the two letters themselves, at the advances the face gives them,
which is what "the ligature is not made" looks like in a number. Every line but
the second and third was already right, which is how the gap stayed open: the
setting looked like it worked, because the half Phase 717 wired does.

## What changed

- `src/render/Canvas2D.cpp` — `layout_text`'s ligature flags, where the
  letter-spacing lane already chooses them:

  ```c++
  const uint8_t lig = letter_spacing_px != 0.0f     ? 0u
                      : text_rendering == "optimizeSpeed" ? TrueTypeFont::kLigContextual
                                                          : TrueTypeFont::kLigNormal;
  ```

  One variable serves the ASCII fast path and both directions of the bidi run
  path, and `fillText`, `strokeText` and `measureText` walk the same layout, so
  the three agree by construction. `kLigContextual` keeps `calt` and everything
  required; a non-zero `letterSpacing` still wins, because Phase 1483's rule is
  about the characters and not the setting.

The shaper needed nothing: `kLigContextual` has meant "`calt` and no optional
ligature" since the ligature bits were added, and it is what CSS's
`font-variant-ligatures: no-common-ligatures` asks for.

## What it was measured with

- `tests/suites/1529-canvas-optimizespeed-drops-the-ligatures.cpp`, 84 checks,
  in six sections: the fixture's own advances (`A` 20, `B` 24, `AB` 32, `A B`
  56) so a width means a glyph; the four values on a canvas and an
  `OffscreenCanvas` (`optimizeSpeed` 44 with 28 columns of ink, the other three
  32 with 18); the interaction with Phase 717's kerning half and Phase 1483's
  letter spacing, which neither may move; the saved state (`save()`, `auto`
  inside it, `restore()` is 44 again; `auto` after the `restore()` is 32); the
  shaper's own answer, where the glyph count is visible — `kLigNormal` one glyph
  of 32, `kLigContextual` two glyphs of 20 and 24, the same two the plain
  `kLigNone` shape gives; and an Arabic word and `e` + `U+0301`, whose advance
  must be identical under both values, since the row's fear was that gating GSUB
  would unjoin or unmark text.
- The suite fails on main's code at its 26th check (`AB` measuring 32 under
  `optimizeSpeed` where the browser says 44) and passes on this change.
- The 17-line reference probe (`tools/watch/chrome.sh` on the same page and
  script) agrees line for line with the engine after the change, and differs on
  the two `optimizeSpeed` lines before it.
- `make test`: **1313 of 1313 suites pass**, this one among them, with the font
  registry put back as it was found; `make diff-computed`,
  `make render-conformance` (`toDataURL` 45,016/45,016) and the document checks
  unchanged.

## What is still open

- **CSS `text-rendering` is stored and read by nobody.** `text-rendering:
  optimizeSpeed` on an *element* reaches `getComputedStyle` and no shaper at
  all — neither the kerning half nor the ligature half — so a page that writes
  it gets the same text as one that does not. That is a layout-side row like
  Phase 717 was a canvas-side one, with its own probe; this phase keeps to the
  canvas because Canvas 2D is where the attribute was live at all.
- **`font-variant-ligatures`** is still absent (Canvas 2D has no such
  attribute; the CSS property is not implemented), so `kLigDiscretionary` and
  `kLigHistorical` are reachable only from a test, as before.
- The row's `fontVariantCaps`/`fontStretch` clauses were stale and are corrected
  in the task file rather than here: caps reach the shaper's features since
  Phase 1392, synthesise since 1395 and paint at the size they measured since
  1506, and `fontStretch` picks width faces since Phase 902.
