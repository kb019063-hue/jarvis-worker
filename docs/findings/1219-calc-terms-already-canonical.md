# The calc() canonicaliser was already in the tree

Cause 8 of Phase 847's declaration-list differential said `calc()` terms were written back in written order. They are not: `normalize_length` → `canonicalize_calc_folded` (src/js/DomStyleBindings.cpp, landed at Phases 932 and 1142) canonicalises at store time, so `getPropertyValue('width')` and `cssText` return `calc(2em + 10px)` for `calc(10px + 2em)`.

The only non-canonical read is `getAttribute('style')`, which reflects the raw source. jsdom and Chromium disagree on plain `getAttribute('style')` (raw string vs canonical `cssText`), so those answers are excluded from Phase 847's grading. The row's graded answers therefore already pass, and the row is struck (phase 1219).
