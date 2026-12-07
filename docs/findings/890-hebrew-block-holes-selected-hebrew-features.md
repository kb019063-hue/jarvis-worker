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
Baseline red/green and full verification are pending; work remains draft/WIP.
See [Phase 890](../phases/890-hebrew-script-identity.md) for commands,
dependencies, inventory and status.

## Still open

General ScriptExtensions, wider script identity, Hebrew shaping/reordering
beyond current coverage, general cluster matching and bidi/browser parity
remain open. Source, style, range, owner/cache and discovery behavior must
be preserved; no speedup is claimed.
