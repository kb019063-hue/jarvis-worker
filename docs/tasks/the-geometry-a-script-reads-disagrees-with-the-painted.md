# The geometry a script reads disagrees with the painted layout.

**The geometry a script reads disagrees with the painted layout.** ~~For the APG automatic-tabs biography panel, the after frame paints the paragraph at y≈560 while `getBoundingClientRect().top` reads **2061.4** … likely a stale-layout or origin-kind mismatch.~~ **CLOSED — Phase 243, finding 247.** The premise was wrong and the rect was innocent: on the pinned page the rect and the painted layout box agree to the decimal on every element (Δy = 0 for `#tab-1`, `#tab-2`, `#tablist-1`, `#tabpanel-2`). The real defect was that `getComputedStyle` read a second cascade (`DomStyleBindings.cpp::style_elements_of`) that collected `<style>` only — a `<link rel=stylesheet>` has no `text_content()`, so a page's linked CSS was painted but invisible to script, and `matches()` said `true` for a rule the resolver had never seen. Fixed by loading linked sheets through `DocumentStyles::load_linked_stylesheet`, the layout's own loader.

**The holdout gate still fails**, for a new and honest reason: `#tabpanel-2 p` reads `top` 680.5 in a 600px viewport because the tabs lay out vertically (y 498/539/589) and `#tablist-1` reports `784 × 22.5` while its children stack to 181px — two separable `inline-block`/flex sizing defects now unmasked, and better claims than this row was. Oracle: `tests/suites/243-a-linked-stylesheet-reaches-the-script.cpp` (a linked and an inline sheet must answer the same, and agree with the layout; reverting the fix fails it on `linked.display == "none"`)

## Files

`src/css/DocumentStyles.cpp` (`load_linked_stylesheet`, `is_stylesheet_rel`), `src/js/DomStyleBindings.cpp` (`style_elements_of`, `sheet_of`, `sheet_text_of`)

## Described in

holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`); measurement re-taken 2026-11-15

## Note

Do not remove the assertion: it still catches a real defect, just the layout's rather than the rect's. The `inline-block` layout half of this row is **Phase 274** (below), which fixes the reason a tab row with text beside it split into three lines; the vertical-tab stacking unmasked here is a *separate* flex/`inline-block` sizing defect and is **still open** — the tabs in this row were all-inline-block children, which the fix deliberately leaves on the existing path
