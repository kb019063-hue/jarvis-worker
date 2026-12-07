# Finding 890: Hebrew block holes select Hebrew features

## Problem

On pristine main `0c8089e42`, `classify_codepoint_script` treats every value
in U+0590..05FF and U+FB1D..FB4F as Hebrew. Independent Unicode 17 Node and
fontTools inventories agree on **134** actual Script=Hebrew scalars and
**29** unassigned holes within those spans. Holes must not force a Hebrew
OpenType plan or visual RTL script run in Latin or mixed-script contexts.

## Witness and intended repair

Phase 890 specifies **360** explicit HarfBuzz script/font contracts, with
RTL Hebrew and independent Python/Rust paragraph-bidi agreement for CLI
ink/area expectations. Hebrew-only `ccmp` exposes the selected plan;
physical-face sentinels witness named/installed mark fallback. Cover every
assigned scalar and every hole in four script contexts, preserving existing
contextual Common/Inherited behavior.

Replace only the Hebrew predicate with the nine exact Unicode 17 ranges.
On production `7870ba8f4` versus pristine main `0c8089e42`, native baseline
fails check **8584** at U+0590; CLI **273/360 → 360/360**, exactly **87**
Latin/mixed hole-context failures repaired. All **134** assigned positives,
**104** mark matches, same-Hebrew hole contexts and six controls are
preserved. Corrected native **13044 checks** and canonical own ASan/UBSan
**13044 checks** pass, no report, sanitizer exclusively after push. Further
verification: full **858-suite** gates, strict **119-page** pixels, isolated
fuzzing, all **22** earlier font CLI checks and isolated costs pass. No
speedup or memory saving is claimed.
See [Phase 890](../phases/890-hebrew-script-identity.md) for commands,
dependencies, inventory and status.

## Still open

General ScriptExtensions, wider script identity, Hebrew shaping/reordering
beyond current coverage, general cluster matching and bidi/browser parity
remain open. Source, style, range, owner/cache and discovery behavior must
be preserved; no speedup is claimed.
