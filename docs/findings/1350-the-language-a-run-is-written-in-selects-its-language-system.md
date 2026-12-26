# Finding 1350: a matched language system replaces the default — per table

What Phase 1350 measured, in the order the questions came up.

## The selection rule (settled against HarfBuzz 12.1.0)

A run's BCP-47 language names OpenType language systems; the first name with
a `LangSys` record in the script's `Script` table wins, and **that record's
feature list replaces `defaultLangSys`'s for the table it is in**. When no
record names the language — or the language is unmapped/`und` — the table's
`defaultLangSys` answers. This is per table: the fixture `1350-locl.ttf` has
GSUB `locl` under `SRB ` only and GPOS `kern` under `dflt` only, and under
`sr` HarfBuzz shapes the `SRB ` substitution but keeps the default kern —
because GPOS has no `SRB ` record at all. The engine's `lookups_for` answers
the same on every case (the `tools/shaping/` differential, 0 mismatches).

Replace, not merge: a `ccmp` under `dflt` that `SRB ` does not list does not
fire under `sr` (`de` stays the default form where `und` shapes `delocl`).
Where a font's named record lists a superset of the default (DejaVu's `SRB `:
`[ccmp, locl]` over `[ccmp]`) the two readings are indistinguishable — the
fixture exists because that question is otherwise untestable.

## An absent `defaultLangSys` is no features

`1350-nodflt.ttf` has GSUB `cyrl` with a `SRB ` record and no default. Per
the standard — and HarfBuzz — `und`/`ru` then shape with no features at all.
Both builders used to fall back to the *first named record* when
`defaultLangSys` offset was zero, which gave every language `SRB `'s `locl`.
The fallback is gone; the fixture pins the standard's answer.

## The BCP-47 mapping

`ot_language_tags` is a table of some sixty primaries plus the script/region
splits that fonts actually carry records for (`sr-Latn`→`SRB `, `pt-br`→
`PTB `, `zh-hans`→`ZHS ` vs `zh-hant`→`ZHT `, `mo`/`ro-md`→`MOL `+`ROM `,
`fr-ca`→`FRC `+`FRA `, `sk`→`SKY `+`SKS `, `es-419`→`ECP `+`ESP ` …), with
`_`→`-`, case folding and longest-prefix matching; unmapped tags and `und`
mean the default. It is deliberately smaller than HarfBuzz's full IANA
mapping: any tag outside the table falls back to `defaultLangSys`, which is
the safe answer but not always HarfBuzz's. The differential pins every tag
the table names; extending the table is ordinary work with no open question
in it.

## DejaVuSans, the font on the shelf

`бгдпт` under `sr`/`mk` shapes `б` as glyph 5040 (the `SRB `/`MKD ` `locl`
form) where `und`/`ru` give 966 — advance widths tie, so glyph ids or ink
say which form; the fixture font exists so a *width* can say it on a page.
DejaVu's `SRB `/`MKD ` lists are supersets of the default, so DejaVu alone
cannot settle replace-vs-merge.

## Where the language does not reach

Canvas `fillText`/`strokeText` stay on the default language system
(DomHtmlBindings' measure path passes no language) — a documented divergence,
not an accident: `ctx.font` carries no language and the canvas element's
`lang` is a claim not yet threaded. The DOM side (layout, painting,
`measure_text` callers, range measurement, `GeneratedFont`) all carry it.

## `xml:lang` in HTML is not a language attribute

Phase 735 had measured it for `:lang()` — Chrome 158 ignores `xml:lang`
written in an HTML document, because the attribute parses in no namespace and
the language algorithm reads `lang` there. Phase 1350's first version had the
style resolver honor `xml:lang` anyway; the trial (browser answers 66 where
the branch answered 62) sent it back to Phase 735's rule: HTML reads `lang`
alone, XML documents read `xml:lang`.

## What the lookup costs, measured

The lot's sanitizer lane sent #1350 back on 24 December 2026 for suite 906's
timing oracle — "32 calls with 4 nested rules took 351.975 ms, more than
300 ms" — reading the phase as a lookup that runs on every style resolution.
It does run on every style resolution, so it was measured: counters in
`resolve_style` and in the font layer, in an ASan build of the suite binary,
over the whole suite-906 process (the timed windows included, and the same
counters in a plain build to check the ASan run was not an artefact).

- `resolve_style` ran **273 times in the process and not once inside a timed
  window** — the count was already 273 at the first window and never grew.
  `getComputedStyle` answers from `compute_block`, which cascades declaration
  blocks to a string and builds no `ComputedStyle` at all.
- The pages carry no `lang` attribute, so the attribute path hit **0** times.
- `ot_language_tags`, `shape_text`, `measure_text` and `shape_glyphs`: **0**
  calls each. No run in suite 906 is measured or painted inside a window, so
  no language reaches the font layer there.
- The phase's entire cost in the run is **0.16 ms**: 19.9 µs of the inherited
  copies (~73 ns a call) and 140.9 µs of the attribute block (~516 ns a
  call), all of it during load and the `painted()` checks before the timing.

So the 351.975 ms is not this lookup: nothing the phase added executes
between that clock's start and stop. The same suite, cut as it is now and
measured with a temporary print of each window's time (not committed), takes
35.6/42.7/56.1/78.6/105.8 ms for the task page at 2/4/8/16/32 rules and
37.1/136.8/113.8/129.9 ms for the nested one at 4/8/16/32 — every one inside its budget of `100 + 50 * rules`,
the failing measurement (rules=4 nested, budget 300) at an eighth of it. The
lot's machines are slower than this sandbox, but not by nine times: the same
lane of `main` passed, and the code the window runs is identical with and
without this phase.

What is paid on every resolution is nonetheless small-change worth making, and
is made: the attribute block took the owner document out of its weak reference
and asked its kind before reading a single attribute, for every element
including the ones with no language at all; `style.lang = parent_style->lang`
copied a `std::string` that is nearly always empty, where the neighbouring
`font_family` is guarded; and `ot_language_tags` rebuilt its answer — a
lower-cased copy of the tag and a scan of sixty entries — once per shaped run,
though the table is a constant. The guard, the ordered lookup and a per-thread
memo of the tag remove those; the answers are unchanged in every case (the
five: HTML with `lang`, HTML without it, XML with `xml:lang`, XML with only
`lang`, no document), which is what suite 1350 and the trial hold.
