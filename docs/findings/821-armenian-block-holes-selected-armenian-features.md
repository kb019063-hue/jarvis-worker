# Finding 821: five Armenian block holes select Armenian-only features

On pristine main `03bee939c`, the Armenian classifier takes all of
U+0530..058F plus U+FB13..FB17. In Unicode 17 five of those values are
unassigned: U+0530, U+0557, U+0558, U+058B and U+058C. They are not strong
Armenian and must not force an Armenian OpenType plan between Latin or
unlike strong neighbors. All **96** actual Armenian scalars remain strong.

Phase 821 uses four exact Unicode 17 ranges instead. Independent exhaustive
Node/fontTools inventories and explicit HarfBuzz font/script runs specify
**122** contracts, including every negative in four contexts and matching
controls. Native exact glyph/advance/offset/font/UTF-8 rows and real CLI
known-ink checks are used. Pristine CLI **107/122 → 122/122**, native baseline
check **3472** at U+0530; repaired **4473 normal + 4473 canonical
ASan/UBSan checks** pass, no report, on production `2579de7b5`. Full **820-suite** regressions, strict **119-page** RGBA
comparison, all sixteen earlier font CLI checks and fuzzing pass. Isolated
main/copy/current costs are recorded without a speedup or memory-saving claim.

The generator also found a version trap: fontTools 4.69.1 carries Unicode 18
script data, assigning three of these values, despite the Node runtime
using Unicode 17. The committed generator pins fontTools **4.61.1** and
asserts the actual Scripts-17.0.0 revision as well as the exhaustive property
agreement. No production dependency or runtime Unicode package is added.

Reproduction and measurements: [Phase 821](../phases/821-armenian-script-identity.md).
General ScriptExtensions, wider fallback and future Unicode-version adoption
remain separate work; no claim of complete Armenian shaping or reference
browser parity is made.
