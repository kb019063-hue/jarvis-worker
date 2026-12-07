# Finding 863: N’Ko block holes select N’Ko features

## Problem

`classify_codepoint_script` on pristine main `e145cf231` maps the complete
N’Ko block U+07C0..07FF to the N’Ko OpenType plan. Independent Unicode 17
Node and fontTools inventories agree that **U+07FB and U+07FC** are unassigned,
not Script=Nko. The **62** actual N’Ko characters occupy U+07C0..07FA and
U+07FD..07FF. The two holes should remain contextual, not force a strong
N’Ko run when Latin or mixed neighbors do not supply one.

## Witness and intended repair

The Phase 863 fixtures exhaust both inventories and specify **96** explicit
HarfBuzz script/font runs. N’Ko is shaped RTL. Independent Python/Rust UAX9
display agreement supplies paragraph ordering for the real CLI ink oracle.
A N’Ko-only `ccmp` makes a falsely selected plan visible; distinct physical
font sentinels also witness named and installed base/mark fallback.

Restrict only the N’Ko classifier predicate to the two exact ranges.
Pristine main fails native check **2968** at U+07FB and real CLI **90/96**
(exactly six Latin/mixed-context failures). On production `6244d3b`, native
**3540 checks** and real CLI **96/96** pass. All 62 positives, 20 mark
matches and same-N’Ko contexts are preserved. Canonical own ASan/UBSan
**3540 checks** pass with no report, after push. Full **849-suite** gates,
strict **119-page** pixel comparison, isolated fuzzing, all **20** earlier
font CLI checks and isolated costs pass. No speedup or memory saving is
claimed. See [Phase 863](../phases/863-nko-script-identity.md) for
commands, dependencies, contracts and current status.

## Still open

General ScriptExtensions and script repertoire completeness, joining and
syllable shaping beyond current coverage, general cluster matching and
bidi/reference-browser parity remain open. This finding neither changes nor
claims them. Existing source, style, range, owner/cache and discovery behavior
must be preserved.
