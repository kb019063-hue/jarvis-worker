# General font-family character and cluster fallback

Phase 656 implements `unicode-range` composite webfont selection from the
roadmap's Tier 1 fonts item. For lists containing restricted faces it retains
the remaining named families, so `OnlyX, Base` can draw Y from Base without
fetching OnlyX. The rule's descriptor is intersected with cmap, members are
tried newest first, and the supported style/weight matching precedes coverage.

**Phase 661 (finding 661)** repairs the general single-codepoint list slice:
all known named families and mapped generics are retained in a private
ordered list, style/weight is selected before cmap, and a miss proceeds to
the next named family before installed fallback. Public family introspection
keeps the first stable family id. Exact glyph-cache keys replace the old
13-bit family-id and 16-bit folded-pointer identities. Independent fontTools
cmap/advance fixtures and real CLI pixels improve **1/12 → 12/12**; the
standalone suite checks all six list orders, supplementary/RTL characters,
installed names/generics, lazy fetches, cache aliases and actual layout.
See [phase](../phases/661-the-next-named-font-is-a-fallback.md) and
[finding](../findings/661-the-next-font-family-was-never-tried.md).

**Phase 684 (finding 684)** adds bounded cmap14 default/non-default UVS
lookup and consumes supported selectors while shaping **within a selected
face**, preserving normalization, advances and source clusters. Selectors
stay with their previous face rather than triggering independent matching.
Independent fontTools/HarfBuzz six-field checks improve **5/15 → 15/15**;
real CLI known ink/area **4/11 → 11/11**. See
[phase](../phases/684-cmap14-variation-glyph-selection.md) and
[finding](../findings/684-the-variation-cmap-was-never-read.md).

**Phase 686 (finding 686)** adds named-family/composite matching for
FE0E/FE0F pairs before nominal base fallback, including non-default UVS-only
bases without ordinary cmap coverage. Style/weight still precedes coverage;
base unicode-range gates lazy loads; default UVS checks the nominal glyph.
Other selectors do not change selection, per CSS Fonts, but may shape in the
selected face. Independent fontTools/HarfBuzz expected-run checks and real
CLI known ink/area improve **6/14 → 14/14**. See
[phase](../phases/686-named-variation-sequence-matching.md) and
[finding](../findings/686-base-coverage-hid-later-variation-fonts.md).

**Phase 693 (finding 693)** searches the requested primary, loaded and lazily
discovered installed faces for FE0E/FE0F support after named sequence misses,
before nominal base fallback. It preserves discovery order and the 24 valid
active-face cap. Stable shared owners retain emitted installed glyphs across
further loads and fallback-list resets; the old vector could invalidate
face-run pointers on growth. Independent fontTools/HarfBuzz expected runs and
a configured real CLI entry point improve **4/14 → 14/14**. See
[phase](../phases/693-installed-variation-sequence-fallback.md) and
[finding](../findings/693-installed-variation-support-was-never-asked.md).

**Phase 707 (finding 707)** matches an isolated base + one nonzero-CCC mark
against ordered named families before nominal per-codepoint fallback. The
selected style/weight's physical member must cover the whole pair or a direct
canonical composite, with matching original-pair or composite unicode-range
eligibility before fetching. Existing source failure memoization, owners and
nominal APIs are preserved. Independent fontTools/NFC/HarfBuzz expected runs
and real CLI ink/area improve **3/14 → 14/14**. See
[phase](../phases/707-named-combining-pair-matching.md) and
[finding](../findings/707-a-base-cmap-hit-split-the-combining-pair.md).

**Phase 718 (finding 718)** adopts optional installed fallback for the same
isolated base + one nonzero-CCC mark slice after named pair matching misses.
The requested primary, loaded and remaining discovered faces are searched
for whole-pair or direct canonical-composite support before nominal fallback,
with discovery order, the 24 valid-face cap and retained owners preserved.
Independent fontTools/NFC/HarfBuzz expected runs and configured real CLI
ink/area improve **4/15 → 15/15**. See [phase](../phases/718-installed-combining-pair-fallback.md) and
[finding](../findings/718-installed-base-coverage-hid-combining-support.md).

**Phase 721 (finding 721)** recognizes single NFC equivalents beyond direct
composition for that isolated two-scalar slice, including singleton aliases,
recursive decomposition and canonical reordering. Canonical-only matches
emit the supported NFC scalar with original byte clusters; literal matches
still shape original text. Corresponding unicode-range eligibility remains
required. Independent Python Unicode/fontTools/HarfBuzz expected runs and
configured CLI ink/area improve **7/20 → 20/20**. See
[phase](../phases/721-canonical-nfc-font-pairs.md) and
[finding](../findings/721-direct-composition-was-not-canonical-equivalence.md).

**Phase 734 (finding 734)** extends the isolated matching unit to a starter
plus **1–31 nonzero-CCC marks** of the same itemized script. Whole literal
coverage or a single NFC equivalent is tried within each selected named face,
then installed fallback, preserving representation-specific unicode-range,
order/style/lazy/owner/byte-cluster contracts. An over-bound or joined/selector
continuation cannot match a prefix. Independent Unicode/fontTools/HarfBuzz
fixtures hold **583** canonical spellings, **4019** normal/sanitizer checks,
and configured CLI improves **2/26 → 26/26**.
See [phase](../phases/734-isolated-multimark-font-fallback.md) and
[finding](../findings/734-a-second-mark-disabled-font-cluster-matching.md).

**Phase 742 (finding 742)** includes ordinary Mn/Mc/Me marks with CCC zero
in the same bounded isolated matcher, using the existing continuation tables
minus non-mark extras, default ignorables, joins and selectors. Full physical
member coverage and literal shaping retain spacing advances; all existing
style/range/order/lazy/cap/owner/cluster contracts are preserved. Independent
Unicode/fontTools/Node data enumerates **141** representative CCC-zero marks,
with **26** explicit HarfBuzz/CLI contracts, **3909** normal/sanitizer checks,
and configured CLI **2/26 → 26/26**. See
[phase](../phases/742-ccc-zero-marks-in-font-fallback.md) and
[finding](../findings/742-zero-combining-class-was-not-a-mark.md).

**Phase 753 (finding 753)** fixes the out-of-block Devanagari itemization
left deferred by Phase 742: all 42 Unicode 17 Script=Devanagari extension
characters (U+A8E0..A8FF, U+11B00..11B09) now enter the existing Dev2 path.
Inherited signs, real script boundaries, font matching policy and literal byte
clusters remain intact. Independent fontTools/HarfBuzz contracts cover all 42
characters plus named/installed matching for all 19 extension marks; configured
real CLI improves **3/83 → 83/83**. See
[phase](../phases/753-devanagari-extension-itemization.md) and
[finding](../findings/753-block-boundaries-lost-devanagari.md).

**Phase 768 (finding 768)** extends Greek script identity beyond the two
existing core blocks to all **168** other Unicode 17 Script=Greek characters
in nine ranges. It retains Inherited behavior and existing matching policy;
independent Grek-only features and three musical-mark named/installed
contracts distinguish correct script selection from mere cmap coverage.
Focused **7065 normal/sanitizer checks** and configured CLI **20/194 → 194/194**
pass, including 17 adjacent non-Greek controls.
The core-block approximations and full Script/ScriptExtensions itemization
remained open after Phase 768; Phase 777 below resolves the Coptic part. See
[phase](../phases/768-greek-out-of-block-itemization.md) and
[finding](../findings/768-greek-script-stopped-at-block-boundaries.md).

**Phase 777 (finding 777)** gives all **137** Unicode 17 Script=Coptic scalars
an internal `copt` identity in the existing generic OpenType path. It removes
the 14 Coptic false positives left in the Greek block by Phase 768, while
retaining Inherited behavior, Greek's actual repertoire and matching policy.
Independent fontTools/HarfBuzz script-only features and all three Coptic-mark
named/installed cases improve configured CLI **9/153 → 153/153**, with Greek,
Latin and neighbor controls. Focused **5589 normal/sanitizer checks**, full
**788-suite** regressions, strict **118-page** pixel comparison and fuzzing
pass. The remaining 36 old Greek-block false positives
and general Script/ScriptExtensions remained open at that phase; Phase 788
below resolves the 36 core false positives. See
[phase](../phases/777-coptic-script-itemization.md) and
[finding](../findings/777-coptic-was-greek-or-latin.md).

**Phase 788 (finding 788)** replaces the two Greek core-block approximations
with exact Unicode 17 Script=Greek ranges, removing the remaining **36**
non-Greek/non-Coptic false positives (4 Common + 32 unassigned). All **518**
Greek characters, Coptic identity and existing Inherited/Common resolution
are preserved. Node/fontTools/HarfBuzz independently specify **672** contracts,
including every negative in four contexts. Baseline CLI **564/672**, focused
baseline check **18880** fails at U+0374; corrected **24262 normal + 24262
canonical ASan/UBSan checks** and CLI **672/672** pass. All **796** engine
suites, earlier font CLI controls, strict **119-page** pixel comparison and
fuzzing pass. General Script/ScriptExtensions and wider fallback remain open. See
[phase](../phases/788-greek-core-script-identity.md) and
[finding](../findings/788-greek-block-holes-selected-greek-features.md).

**Phase 796 (finding 796)** gives all **508** Unicode 17 Script=Cyrillic
scalars strong Cyrillic identity. It adds the missing **78** phonetic,
Extended-C/D and combining-half-mark scalars; only the script classifier's
FE20..FE2F Inherited rule narrows to FE20..FE2D. Genuine Inherited behavior
and matching policy are retained. Node/fontTools/HarfBuzz independently
specify **732** contracts, including all 56 Cyrillic marks in Latin/Cyrillic
contexts and named/installed matching. Baseline CLI **651/732**, native
baseline check **11428** at U+1C80; corrected **26433 normal + 26433 canonical
ASan/UBSan checks**, no report, and CLI **732/732** pass. Final integrated **802-suite**
regressions, fourteen earlier font CLI checks, strict **119-page** RGBA
comparison and fuzzing pass. General ScriptExtensions and wider fallback remain open. See
[phase](../phases/796-cyrillic-script-identity.md) and
[finding](../findings/796-cyrillic-extensions-lost-their-script.md).

**Phase 807 (finding 807)** replaces the three Georgian block approximations
with ten exact Unicode 17 Script=Georgian ranges, preserving all **173**
Georgian scalars and contextual Inherited/Common behavior. It removes **19**
non-Georgian strong-script false positives: Common U+10FB and 18 unassigned
holes. Node/fontTools/HarfBuzz independently specify **255** contracts,
including every negative in four contexts and named/installed Inherited-mark
matches. Baseline CLI **198/255**, native check **6244** at U+10C6; corrected
**9261 normal + 9261 canonical ASan/UBSan checks**, no report, and CLI
**255/255** pass. Full **809-suite** regressions, strict **119-page** RGBA
comparison, fifteen earlier font CLI checks and fuzzing pass. General
ScriptExtensions and wider fallback remain open. See [phase](../phases/807-georgian-script-identity.md) and
[finding](../findings/807-georgian-block-holes-selected-georgian-features.md).

**Phase 821 (finding 821)** replaces Armenian block membership with four
exact Unicode 17 Script=Armenian ranges, preserving all **96** Armenian
scalars and removing five unassigned false positives (U+0530, U+0557..0558,
U+058B..058C). Independently versioned Node/fontTools inventories and
HarfBuzz define **122** contracts. Pristine CLI **107/122 → 122/122**,
native baseline check **3472** at U+0530; corrected **4473 normal + 4473
canonical ASan/UBSan checks**, no report, pass. Full **820-suite** regressions,
strict **119-page** RGBA comparison, sixteen earlier font CLI checks and
fuzzing pass. General ScriptExtensions,
future Unicode-version adoption and wider fallback remain open. See
[phase](../phases/821-armenian-script-identity.md) and
[finding](../findings/821-armenian-block-holes-selected-armenian-features.md).

**Phase 825 (finding 825)** replaces the Thai block approximation with two
exact Unicode 17 Script=Thai ranges. All **86** Thai scalars and existing
Thai preprocessing/mark behavior remain; **42** false positives (Common
baht sign U+0E3F + 41 unassigned holes) become contextual. Independently
versioned Node/fontTools/HarfBuzz specify **292** contracts. Pristine CLI
**166/292 → 292/292**, native baseline check **4275** at U+0E00; repaired
**10604 normal + 10604 canonical ASan/UBSan checks**, no report, pass.
Full **826-suite** regressions, strict **119-page** RGBA comparison,
seventeen earlier font CLI checks and fuzzing pass. General ScriptExtensions
and wider fallback/shaping remain open. See
[phase](../phases/825-thai-script-identity.md) and
[finding](../findings/825-thai-block-holes-and-baht-selected-thai-features.md).

**Phase 833 (finding 833)** replaces the Lao block approximation with eleven
exact Unicode 17 Script=Lao ranges, preserving all **83** Lao scalars and
existing preprocessing/mark behavior. **45** unassigned strong-script false
positives become contextual. Independently versioned Node/fontTools/HarfBuzz
specify **303** contracts. Pristine CLI **168/303 → 303/303**, native baseline
check **4239** at U+0E80; repaired **11000 normal + 11000 canonical
ASan/UBSan checks**, no report, pass. Full **829-suite** regressions, strict
**119-page** RGBA comparison, eighteen earlier font CLI checks and fuzzing
pass. General ScriptExtensions and wider fallback/shaping remain open. See [phase](../phases/833-lao-script-identity.md) and
[finding](../findings/833-lao-block-holes-selected-lao-features.md).

**Phase 854 (finding 854)** narrows Thaana block membership to exact Unicode
17 Script=Thaana, preserving all **50** scalars and excluding **14** unassigned
holes. Node/fontTools inventories and explicit RTL HarfBuzz runs define
**134** contracts; independent Python/Rust bidi checks predict CLI visual
cluster order. Pristine CLI **92/134 → 134/134**, native baseline check
**2608** at U+07B2; repaired **4908 normal + 4908 canonical ASan/UBSan
checks**, no report, pass. Full **834-suite** regressions, strict **119-page**
RGBA comparison, nineteen earlier font CLI checks and fuzzing pass. General
ScriptExtensions, bidi coverage and wider fallback/shaping
remain open. See [phase](../phases/854-thaana-script-identity.md) and
[finding](../findings/854-thaana-block-holes-selected-thaana-features.md).

**Phase 863 (finding 863)** repairs exact Unicode 17 N’Ko
identity: **62** N’Ko scalars and two unassigned block holes, **U+07FB and
U+07FC**. Independently versioned Node/fontTools inventories and **96**
HarfBuzz contracts include visual RTL native shaping and separate Python/Rust
paragraph bidi witnesses for real CLI ink. Baseline CLI **90/96** improves
to **96/96**, and **3540 normal + 3540 canonical ASan/UBSan checks** pass
on `6244d3b`, no report. Full **849-suite** gates, strict **119-page** pixels,
all **20** earlier font CLI controls, fuzzing and isolated costs pass. No general joining,
ScriptExtensions, bidi or matching change is intended. See
[phase](../phases/863-nko-script-identity.md) and
[finding](../findings/863-nko-block-holes-selected-nko-features.md).

**Phase 871 (finding 871)** repairs complete Unicode 17
Syriac identity: **88** scalars including **11** previously omitted supplement
letters, excluding three unassigned block holes **U+070E/U+074B/U+074C**.
Independent Node/fontTools inventories and **162** HarfBuzz contracts include
visual RTL native shaping and separate Python/Rust paragraph-bidi witnesses
for real CLI ink. CLI **142/162 → 162/162** and **5916 native checks** pass
on `e757884b`, plus **5916 canonical ASan/UBSan checks**, no report. Full
**854-suite** gates, strict **119-page** pixels, all **21** earlier font CLI
controls, fuzzing and isolated costs pass. No general joining, ScriptExtensions, bidi or matching
change is intended. See [phase](../phases/871-syriac-script-identity.md) and
[finding](../findings/871-syriac-supplement-and-block-holes-misitemized.md).

**Phase 890 (finding 890)** repairs exact Unicode 17 Hebrew
identity: **134** scalars and **29** unassigned block false positives.
Independent Node/fontTools inventories and **360** HarfBuzz contracts include
visual RTL native shaping and separate Python/Rust paragraph-bidi witnesses
for real CLI ink. CLI **273/360 → 360/360** and **13044 native checks** pass
on `7870ba8f4`, plus **13044 canonical ASan/UBSan checks**, no report. Full
**858-suite** gates, strict **119-page** pixels, all **22** earlier font CLI
controls, fuzzing and isolated costs pass. No general Hebrew shaping/reordering, ScriptExtensions,
bidi or matching change is intended. See
[phase](../phases/890-hebrew-script-identity.md) and
[finding](../findings/890-hebrew-block-holes-selected-hebrew-features.md).

**Phase 912 (finding 912)** adds Arabic Extended-C script
identity for **21** Unicode 17 assigned characters; **43** unassigned holes
stay contextual. Independent Node/fontTools inventories and **213** HarfBuzz
contracts include visual RTL native shaping and separate Unicode 17 Python
UAX9 / class-equivalent Rust paragraph-order witnesses for CLI ink. CLI
**180/213 → 213/213**, native **7752 checks** pass on `5c838436d` with fixture
head `b089c33b3`. Eight ordinary/Inherited/digit controls and all hole guards
are preserved. Canonical own sanitizer, 871-suite gates, 23 earlier CLI checks, strict
119-page pixels and isolated fuzz pass; two isolated cost runs are recorded
in the phase, including the slower Greek control. This is not exact Arabic identity or
general joining/bidi/matching. See
[phase](../phases/912-arabic-extended-c-itemization.md) and
[finding](../findings/912-arabic-extended-c-lost-its-script.md).

**Phase 927 (finding 927)** gives shared danda
local context without losing Indic boundaries. The exact core Script
predicate excludes Common U+0964/U+0965, while the resolver retains their
supported Dev2 ScriptExtensions preference at either Indic boundary and
the legacy plan when isolated word shaping supplies neither boundary.
All164 strong Devanagari scalars and Inherited U+0951..0954 are preserved.
Same-main CLI **201/211 →211/211**, **5917 native checks** pass; independent
Chromium158 trial: **209 questions, ten mended, zero LOST**, eight existing
mismatches retained. The initial Common-only draft lost four browser cases
and was rejected before landing. Final published-head5917-check sanitizer, all895 suites, broad gates,
strict119-page pixels, exclusive fuzz and24 earlier CLI checks pass. Two
isolated31-repetition cost runs retain ten invariant RGBA rows; slower
controls remain recorded without an optimization claim.
Pre-existing [normalization](927-devanagari-nukta-normalization.md) and
[word/digit-context](927-danda-loses-paragraph-context.md) gaps stay open with
separate red diagnostics, not passing floors. This is not general
ScriptExtensions/Indic/browser parity. See
[phase](../phases/927-devanagari-script-itemization.md) and
[finding](../findings/927-danda-punctuation-forced-devanagari.md).

**Still open:** platform font discovery beyond the current directories/cap.
Complete UAX #29/Indic-conjunct and script-specific cluster matching, runs over
32 input scalars, larger canonical clusters, aggregation across composite subset members,
installed matching for larger clusters and shaping-run coverage beyond nominal
cmap remain open. Other base/mark sequences can still split across fonts.
Add independent reference-shaper/cmap checks for broader combining sequences,
default ignorables and script-specific fallback. Neither named pair nor
variation matching is complete cluster fallback.

**Phase 669 (finding 669)** retains all-source failure for a registered
webfont entry, so later glyph/metrics/paint lookups do not restart its
failed source list. Failure does not evict successfully loaded faces; new
registrations and clearing/re-registering start fresh. The marker is scoped
to the entry, not shared by URL, family, glyph, style or range. Source order
and later-family/composite fallback stay intact. See
[phase](../phases/669-failed-webfonts-are-not-retried.md) and
[finding](../findings/669-font-failures-were-forgotten-between-glyphs.md).

The wider fallback/cache model, asynchronous font loading, script-visible
loading/retry APIs, repeated successful-source fetches after eviction,
installed-file failures and bounded list-resolution storage remain open.
The eight-entry
loaded-family cache uses shared owners so emitted shaped glyphs survive
cache eviction. Phase 661 fixes exact glyph-key identities, not every cache
lifetime or resource bound. Single-unrestricted-family installed RTL fallback
retains the existing common-space/run heuristic; explicit lists honor their
named order per character.

## Files

`src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`,
`tests/font/`, `tests/suites/656-unicode-range-webfonts.cpp`,
`tests/suites/661-font-family-list-fallback.cpp`, `ROADMAP.md`.

## Described in

[Phase 656](../phases/656-unicode-range-webfonts.md),
[finding 656](../findings/656-unicode-range-was-not-a-font-boundary.md),
[Phase 661](../phases/661-the-next-named-font-is-a-fallback.md),
[finding 661](../findings/661-the-next-font-family-was-never-tried.md),
CSS Fonts 4 font matching and first available font.

## Note

Use fonts whose actual cmap and advance differ, not family-registration tests
alone. Preserve style/weight-before-coverage and reverse order within a
matching composite. Do not treat a family whose glyph is missing as permission
to select an unrelated weight of that same family.
