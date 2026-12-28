# A run is shaped under `defaultLangSys` whatever language the page writes it in

**What was wrong:** Every run was shaped under its script's `defaultLangSys`.
The engine had no notion of the language a run is written in: `lang`/`xml:lang`
reached `:lang()` matching and nothing else, `GSUB`/`GPOS` read only the
default language system's feature list (and, when a script had no
`defaultLangSys` at all, the first named `LangSys` record's features were
promoted to everyone's), and no BCP-47 subtag was ever mapped to an OpenType
language tag. Serbian `б` and Russian `б` were the same glyph even in a font
— DejaVuSans — that carries a `SRB ` language system whose `locl` feature
gives Serbian its own form.

**What changed:** The language of a run now selects its language system.

- `ot_language_tags()` maps a BCP-47 language tag to the OpenType 4-character
  tags it names (`sr` → `SRB `, `sr-Latn` → `SRB `, `mk` → `MKD `,
  `pt-br` → `PTB `, `zh-hant` → `ZHT `, `mo` → `MOL ` then `ROM `,
  `fr-ca` → `FRC ` then `FRA ` …): case- and separator-insensitive,
  longest-prefix, the first tag with a `LangSys` record wins, and an
  unmapped or empty tag means the default.
- GSUB and GPOS plans carry every `LangSys` record's resolved lookup list
  beside `defaultLangSys`'s. A matched record's list **replaces** the default
  for its own table (per table: a table whose script has no record for the
  language keeps its `defaultLangSys` answers — a kern under `dflt` survives
  a `locl` under `SRB `). HarfBuzz 12.1.0 answers the same on the same
  tables; the fixtures that pin it are `tests/font/1350-locl.ttf` (selection
  and replace-vs-default) and `tests/font/1350-nodflt.ttf` (an absent
  `defaultLangSys`), both built by `tools/shaping/make_locl_fixture.py`.
- An absent `defaultLangSys` is no features at all — not the first named
  record's, as the GSUB/GPOS builders used to fall back to.
- `ComputedStyle.lang` (own `lang`/`xml:lang` attribute, else inherited)
  reaches `shape_text`, `measure_text`, `draw_text`, and the layout and
  range-measurement call sites; `MeasureKey` includes it.

**How it was verified:**

- `tests/suites/1350-a-run-is-shaped-under-the-language-it-is-written-in.cpp`
  pins the BCP-47 mapping, the fixture rows for `sr`/`sr-Latn`/`ru`/`mk`/`zz`/
  `und` (replace semantics, the kern that survives, and the absent default),
  `measure_text`/`shape_text` at 20px, and `lang` inheritance, own-attribute
  override, the empty attribute, `xml:lang`, and a subtag through page layout.
- `build/shaping-venv/bin/python tools/shaping/compare.py` — the shaping
  differential against HarfBuzz 12.1.0 — matches on **26 of 28** cases on
  DejaVuSans (2 unsupported: Devanagari and CJK coverage DejaVu lacks) and
  **7 of 7** shapeable cases on the fixture, 0 mismatches; the 14 new
  language-tagged cases (`sr`, `mk`, `ru`, `ro`, `mo`, `ca`, `ur`, `sd`, `ku`,
  `zz`, `sr-Latn`, `zh`-side control) are part of it.
- `tools/watch/try.sh docs/probe-1350/lang` — the trial page in Chromium 158
  on `main` and with the branch: **25 lines**, main differed on **6**, the
  branch on **0**: **6 mended, 0 lost**. The trial also caught the one
  behavior the phase had wrong at first — `xml:lang` written in an HTML
  document is not a language attribute (Phase 735 had measured that for
  `:lang()`; the style resolver now follows the same rule).
