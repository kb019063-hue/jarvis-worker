# Finding 912: Arabic Extended-C loses its script identity

Pristine main `08cf86841` recognizes several Arabic blocks but omits
Extended-C. Independent Unicode 17 Node/fontTools inventories agree on **21**
Arabic characters there (six letters/modifier letters, nine punctuation/
symbols, six marks), in U+10EC2..10EC7, U+10ED0..10ED8 and U+10EFA..10EFF.
Without that identity, Arabic features, native visual RTL runs and bounded
script-aware combining matching can select the wrong plan.

Phase 912 specifies **213** independent HarfBuzz contracts with explicit RTL
Arabic. All **43** unassigned holes are guarded in four contexts against an
over-broad block inclusion. Unicode 17 bidi classes feed a separate Python
UAX9 source-index oracle, cross-checked with Rust on distinct class-equivalent
representatives (not a claim that Rust knows all new Unicode 17 characters).
Glyph outlines and visual clusters supply real CLI ink expectations.

Add only the three assigned ranges to the Arabic predicate, preserving its
digit and Inherited policies. Pristine CLI **180/213 → 213/213** on production `5c838436d`, fixture
head `b089c33b3`: exactly 21 feature and 12 mark-match failures repaired.
Baseline native check **11** fails at U+10EC2; corrected **7752 checks** pass.
All 172 hole-context rows and eight ordinary/Inherited/digit controls are
preserved. Canonical own ASan/UBSan **7752 checks** pass without a report, exclusively
after push. Full **871-suite** gates, strict **119-page** pixels and
isolated fuzzing pass. All **23** earlier CLI checks pass. Two isolated
31-repetition cost runs preserve every invariant pixel row; Greek control
measures **2.0% / 7.6%** slower, with no speedup/zero-overhead or memory-saving
claim. The first main refresh reruns **875 suites**, same-main **180/213 → 213/213**,
canonical **7752** sanitizer checks, isolated fuzz and strict **119-page**
pixels successfully. A third isolated31-repetition run does not reproduce
the Greek slowdown; Arabic Inherited is **1.9%** slower. All costs and build
sizes remain recorded in the phase. Second/last main refresh passes
**876 suites**, same-main CLI and strict pixels, own7752 sanitizer checks
and isolated fuzz; fourth31-repetition costs record a **3.3%** slower system
control, with no zero-overhead claim. The bounded repair is complete. See
[Phase 912](../phases/912-arabic-extended-c-itemization.md) for reproducible
commands, dependencies, oracle limits and status.

**Still open:** exact Arabic script identity beyond this block, general
ScriptExtensions, joining/reordering, larger cluster matching and bidi/browser
parity. No matching, loader, discovery, API, cache or ownership change.

Phase 912 bidi provenance: the committed, SHA256-pinned Unicode17
`912-DerivedBidiClass-17.0.0.txt` supplies explicit classes and normative
`@missing` defaults; unicodedata2 17.0.0 must independently agree on assigned
fixture scalars. Source revision:
`unicode-org/unicodetools@48afe632bf194a20bcd27c3488b49dc23274b684`,
`unicodetools/data/ucd/17.0.0/extracted/DerivedBidiClass.txt`. Original header
and Unicode License V3 are retained (`912-Unicode-LICENSE.txt`). Thus the
AL default is checked from upstream data, not assumed from engine behavior.
