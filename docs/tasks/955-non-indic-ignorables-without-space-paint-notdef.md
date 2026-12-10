# Non-Indic default ignorables paint notdef when the font has no space glyph

**Repaired in Phase 977** ([phase](../phases/977-default-ignorables-without-space.md),
[finding](../findings/977-invisible-controls-painted-missing-glyphs.md)).

A surviving default-ignorable used the selected face's space glyph at zero
advance. Without nominal U+0020 coverage this was glyph0 and painted visible
notdef. Phase955 repaired only its new Indic retention path; non-Indic and
visual RTL output still had this pre-existing defect.

Phase 977 applies HB12.1's missing-space deletion policy across scripts and
output orders, after normalization/GSUB/GPOS/attachment propagation. An
in-place compaction merges removed source clusters like HB. Real-space
hidden slots, visible missing glyph0 and GSUB-consumed controls survive.
No normalization, matching/discovery, script-context, API/resource or loading
policy changes. Six deterministic fonts,690 direct contracts,576 public
contracts and16992 native/published-sanitizer checks pass; configured CLI
339/516→516/516. A taller notdef makes visual RTL extra ink observable rather
than letting the following base cover it.

The original955 bare `A+U+E0100` witness still uses `955-no-space.ttf`:
HB12.1 glyph59/advance2000, expected400 black pixels/20px at20px font size.
The configured CLI now paints400/20 rather than main's504/57. No trailing X
is used to hide extra ink. Build the host with
`python3 tests/font/927-build-cli-fixture.py --output build/977-cli`, embed
that font in a20px black-on-white div and render the bare text with
`build/977-cli 0 --render-png OUT.png PAGE.html`.

The independent526-case Chromium width trial agrees on both builds, as
before. Actual PNG ink instead mends177 cases with zero LOST: main187 wrong,
candidate10 wrong. The ten unchanged RTL joiner paint/context cases remain
as explicit diagnostics and a [separate task](977-rtl-joiner-loses-its-script-in-layout.md).
They are not part of this output-policy repair and are not candidate-only
regressions. Broad926-suite gates, strict119-page pixels, complete exclusive
fuzz and isolated main/copy/candidate costs are recorded in the phase.

## Files

`src/render/FontRenderer.cpp`, `tests/font/977-*`,
`tests/suites/977-ignorables-without-space.cpp`, `tools/shaping/README.md`.

## Described in

[Phase955](../phases/955-font-aware-devanagari-nukta-normalization.md),
[Phase 977](../phases/977-default-ignorables-without-space.md).
