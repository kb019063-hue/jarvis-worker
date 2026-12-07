# Finding 912: Arabic Extended-C loses its script identity

Pristine main `08cf86841` recognizes several Arabic blocks but omits
Extended-C. Independent Unicode 17 Node/fontTools inventories agree on **21**
Arabic characters there (six letters/modifier letters, nine punctuation/
symbols, six marks), in U+10EC2..10EC7, U+10ED0..10ED8 and U+10EFA..10EFF.
Without that identity, Arabic features, native visual RTL runs and bounded
script-aware combining matching can select the wrong plan.

Phase 912 specifies **211** independent HarfBuzz contracts with explicit RTL
Arabic. All **43** unassigned holes are guarded in four contexts against an
over-broad block inclusion. Unicode 17 bidi classes feed a separate Python
UAX9 source-index oracle, cross-checked with Rust on distinct class-equivalent
representatives (not a claim that Rust knows all new Unicode 17 characters).
Glyph outlines and visual clusters supply real CLI ink expectations.

Add only the three assigned ranges to the Arabic predicate, preserving its
digit and Inherited policies. Baseline red/green and full verification are
pending; this is not finished work. See
[Phase 912](../phases/912-arabic-extended-c-itemization.md) for reproducible
commands, dependencies, oracle limits and status.

**Still open:** exact Arabic script identity beyond this block, general
ScriptExtensions, joining/reordering, larger cluster matching and bidi/browser
parity. No matching, loader, discovery, API, cache or ownership change.
