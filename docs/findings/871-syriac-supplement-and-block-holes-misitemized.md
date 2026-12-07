# Finding 871: Syriac Supplement and block holes are misitemized

## Problem

`classify_codepoint_script` on pristine main `966c74d9` maps U+0700..074F
to Syriac but omits U+0860..086A. Independent Unicode 17 Node and fontTools
inventories agree that **88** scalars are Script=Syriac (`Syrc`), including
these **11** supplement letters. Conversely **U+070E, U+074B and U+074C**
are unassigned, not strong Syriac. Both errors can select the wrong OpenType
plan, changing glyph substitutions, metrics and visual order.

## Witness and intended repair

The Phase 871 fixtures exhaust both inventories and specify **162** explicit
HarfBuzz script/font contracts. Syriac is shaped RTL. Independent Python/Rust
UAX9 display agreement supplies paragraph ordering for the real CLI ink
oracle. A Syriac-only `ccmp` makes a wrongly selected plan visible; distinct
physical-font sentinels witness named and installed base/mark fallback.

Change only the Syriac classifier predicate to four exact Unicode 17 ranges.
On production `e757884b` versus pristine main `966c74d9`, native baseline
fails check **4799** at U+0860; CLI **142/162 → 162/162**, exactly **20**
failures repaired (11 supplement letters, nine Latin/mixed hole contexts).
All **77** old positives, **56** mark matches and controls are preserved.
Corrected native **5916 checks** and canonical own ASan/UBSan **5916 checks**
pass, no report, sanitizer exclusively after push. Full **854-suite** gates,
strict **119-page** pixels, isolated fuzzing, all **21** earlier font CLI
checks and isolated costs pass. No speedup or memory saving is claimed.
See [Phase 871](../phases/871-syriac-script-identity.md) for commands,
dependencies, contracts and current status.

## Still open

General ScriptExtensions and script repertoire completeness, Syriac joining
and syllable shaping beyond current coverage, general cluster matching and
bidi/reference-browser parity remain open. This finding neither changes nor
claims them. Existing source, style, range, owner/cache and discovery behavior
must be preserved.
