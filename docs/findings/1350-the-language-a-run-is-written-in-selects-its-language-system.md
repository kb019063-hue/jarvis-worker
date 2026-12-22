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
