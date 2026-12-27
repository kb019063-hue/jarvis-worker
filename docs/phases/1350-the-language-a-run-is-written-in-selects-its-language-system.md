# Phase 1350: the language a run is written in selects its language system

[Finding 1350](../findings/1350-the-language-a-run-is-written-in-selects-its-language-system.md),
[task](../tasks/1350-a-run-is-shaped-under-the-language-it-is-written-in.md).

## What was wrong

Every run was shaped under its script's `defaultLangSys`. `lang`/`xml:lang`
reached `:lang()` matching and nothing else; the GSUB/GPOS builders read only
the default language system's feature list — and when a script had no
`defaultLangSys`, they promoted the first named `LangSys` record's features to
everyone's default. No BCP-47 subtag was ever mapped to an OpenType language
tag. Serbian `б` and Russian `б` were one glyph even in DejaVuSans, whose
`SRB ` language system gives Serbian its own form.

## What changed

- `ot_language_tags()` (FontRenderer) maps a BCP-47 tag to the OpenType
  4-character language tags it names: case- and separator-insensitive,
  longest-prefix, first tag with a `LangSys` record wins, unmapped or empty
  means the default. Around sixty primaries and the common script/region
  splits (`sr-Latn`→`SRB `, `pt-br`→`PTB `, `zh-hant`→`ZHT `,
  `mo`→`MOL `+`ROM `, `fr-ca`→`FRC `+`FRA `, `sk`→`SKY `+`SKS ` …).
- GSUB and GPOS plans carry every `LangSys` record's resolved lookup list
  beside `defaultLangSys`'s (`GsubScriptPlan::langs` / `GposScriptPlan::langs`,
  `lookups_for(language_tags)`): a matched record REPLACES the default for its
  own table; a table whose script has no record for the language keeps its
  `defaultLangSys` answers. An absent `defaultLangSys` is no features at all —
  the first-record promotion in both builders is gone.
- `shape_glyphs` takes the run's OpenType language tags; `shape_text` (both
  overloads), `measure_text` and `draw_text` take the run's BCP-47 language and
  convert once. `MeasureKey` includes it, so the measure cache cannot mix
  languages. `ComputedStyle.lang` (own `lang` attribute — the Phase 735
  document-language rule, `xml:lang` only in XML — else inherited; an empty
  attribute stops inheritance) is threaded through PaintCommand's
  `DrawTextCommand.language`, BitmapRenderer, LayoutBox, FloatTableLayout,
  DomStyleBindings' `GeneratedFont`, and DomTraversalBindings' range
  measurement. Main's own additions share these signatures — `oblique_skew`
  on `shape_text`/`draw_text`, `letter_spacing`/`word_spacing` on
  `measure_text`/`draw_text` (Phases 1320/1329), and `caps_flags` on all
  three plus `shape_glyphs` (Phase 1349) — each before the language,
  which stays last; `MeasureKey` carries caps, spacing and language.
  The mask path of a layered `draw_text` follows main as it now stands:
  same slant, separations and caps as the fill, and the same language.

## How it was verified

- `tests/suites/1350-a-run-is-shaped-under-the-language-it-is-written-in.cpp`
  (ASan+UBSan green): the mapping table; fixture rows for `sr`/`sr-Latn`/
  `ru`/`mk`/`zz`/`und` on `tests/font/1350-locl.ttf` (replace semantics, the
  kern under `dflt` that survives a record on the other table) and
  `1350-nodflt.ttf` (an absent `defaultLangSys` gives no features — the old
  builders gave everyone `SRB `'s); `measure_text` 62.0/66.0 at 20px and
  `shape_text` glyph advances; and page layout: `lang` inherited, own
  attribute overriding, empty attribute stopping, `xml:lang` inert in HTML,
  subtags reaching the font layer.
- The shaping differential (`tools/shaping/compare.py`, pinned uharfbuzz
  0.52.0 / HarfBuzz 12.1.0): **26 match, 0 mismatch** on DejaVuSans (2
  unsupported: coverage DejaVu lacks), **7 match, 0 mismatch** on each
  fixture font; the 14 language-tagged cases are part of it.
- `tools/watch/try.sh docs/probe-1350/lang` in Chromium 158: **25 lines**,
  main differed on **6**, the branch on **0** — **6 mended, 0 lost**. The
  trial caught the phase's one wrong assumption first (that `xml:lang` sets
  the language in HTML; Phase 735 had measured the opposite for `:lang()`).
- `make check` and `make -j1 asan-suite SUITE=tests/suites/1350-…cpp` green.
- Merged `main` twice as it moved under the phase: first at `2fcd5e95f`
  (1329's `oblique_skew`, 1320's two separations), then at `16932b77f`
  (1349's `caps_flags` beside the language parameter, 1346's
  `font_width_class` at DomTraversal's caret and range measurements — kept
  as main has it, caps left at its default there, only the language
  appended). On the second merge the whole plain build passed (1,219
  suites, cross-origin 114/0), the shaping-oracle self-test passed with
  the probe's `--lang` and `--caps=` flags side by side, and the trial,
  main rebuilt at `16932b77f`, again answered **25 lines; main 6, branch 0;
  mended 6, LOST 0**.
- Sent back once for cost (finding, "What the lookup costs, measured"): the
  sanitizer lot failed suite 906's timing oracle, which reads the language
  lookup as work done on every style resolution. Counters say the lookup is
  not in the timed window at all — `resolve_style` runs 273 times in the
  process, none inside a window, and the font layer is not reached — for a
  phase total of 0.16 ms in that suite. The per-resolution work that does
  exist was still cut: the document's kind is asked only of an element that
  carries a language attribute, the inherited copy is guarded like the
  `font_family` beside it, and `ot_language_tags` answers from a per-thread
  memo. Behaviour is what it was: the `locl` fixtures, the differential
  (26/0 on DejaVuSans, 7/0 per fixture) and the trial (25 lines, main 6,
  branch 0, LOST 0) say the same as before the cut.
