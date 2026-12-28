# The geometry a script reads disagrees with the painted layout.

**The geometry a script reads disagrees with the painted layout.** ~~For the APG automatic-tabs biography panel, the after frame paints the paragraph at y≈560 while `getBoundingClientRect().top` reads **2061.4** … likely a stale-layout or origin-kind mismatch.~~ **CLOSED — Phase 243, finding 247.** The premise was wrong and the rect was innocent: on the pinned page the rect and the painted layout box agree to the decimal on every element (Δy = 0 for `#tab-1`, `#tab-2`, `#tablist-1`, `#tabpanel-2`). The real defect was that `getComputedStyle` read a second cascade (`DomStyleBindings.cpp::style_elements_of`) that collected `<style>` only — a `<link rel=stylesheet>` has no `text_content()`, so a page's linked CSS was painted but invisible to script, and `matches()` said `true` for a rule the resolver had never seen. Fixed by loading linked sheets through `DocumentStyles::load_linked_stylesheet`, the layout's own loader.

**The holdout's tab-stacking report no longer reproduces (re-measured 2026-12-07; Phase 886, [finding 886](../findings/886-the-tab-stacking-was-read-from-an-older-run.md)).** The holdout note above said the tabs stack vertically (y 498/539/589) and `#tablist-1` reports `784 × 22.5` while its children stack to 181px. Re-measured on `main` `833da3b`, with the holdout's own pipeline (`capture.py` at the pinned SHA, the native driver, `run.py`): H2 passes both gates. The first tab click lands at (101.903, 300), and Chromium's reference click is at (101.88, 298.48). A layout dump of the captured page with its real stylesheets (`base.css` from the Reviewer-b repo, `core.css`, `tabs.css`) puts all four tabs on one row at y 749.6. The `22.5` figure is the `<h3 id="tablist-1">` heading, not the tab list. So the stacking is not reproduced on the current engine. This is one page in one state, not a proof that no page stacks; the holdout's README still describes the older run and is stale on this point.

Oracle: `tests/suites/243-a-linked-stylesheet-reaches-the-script.cpp` (a linked and an inline sheet must answer the same, and agree with the layout; reverting the fix fails it on `linked.display == \"none\"`)

## Files

`src/css/DocumentStyles.cpp` (`load_linked_stylesheet`, `is_stylesheet_rel`), `src/js/DomStyleBindings.cpp` (`style_elements_of`, `sheet_of`, `sheet_text_of`)

## Described in

holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`); measurement re-taken 2026-11-15

## Note

Do not remove the assertion: it still catches a real defect, just the layout's rather than the rect's. The `inline-block` layout half of this row is **Phase 274** (below), which fixes the reason a tab row with text beside it split into three lines; the vertical-tab stacking unmasked here was a *separate* flex/`inline-block` sizing defect, and it does **not reproduce** on `833da3b` (see the paragraph above) — the tabs in this row were all-inline-block children, which the fix deliberately leaves on the existing path
