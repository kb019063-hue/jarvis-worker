# Finding 1005 — `mask-repeat` was not a CSS property here

Scripts wrote an expando while the declaration and computed-style paths did
not know `mask-repeat`. Phase 1005 adds the repeat grammar, declaration
serialization, initial value and layer-list computation. An independent
shared Chromium/jsdom probe heals 323 browser differences, loses none, and
matches jsdom on all 437 lines. [Phase 1005](../phases/1005-mask-repeat-cssom.md)
records the reproducible probes, the references' list disagreement and the
separate mask shorthand and custom-property gaps.
