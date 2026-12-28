# Finding 1230 — the 256th sheet was the last one read

**Status: fixed.** `DocumentStyles::build_resolver` stopped its walk of a
document at the 256th stylesheet, so a page with more had no rule, and no
generated box, after it. The walk now reads every sheet a document has, and
Chromium 158's answers are the engine's.

**Severity:** a page whose CSS is one small `<style>` per case — the shape a
trial page takes, and the shape a component library's per-component styles take
— silently lost every rule after its 255th case. The loss was invisible to the
object model (`document.styleSheets.length` was right) and to the script-facing
cascade (`getComputedStyle` was right), so the two cascades disagreed about the
same box: the computed reader said 50px and the painted box said 20px. A script
that measured its own page to place something got a number the paint did not
honour.

**Found by:** the landing session's page of 11 December 2026, which puts one
`<style>` element a case; the row was filed as task 990 and carried by the
watch. The constant has stood since Phase 36, and no test or document named it.

**What changed:** `src/css/DocumentStyles.cpp`. `kMaxTotalSheets = 256`, the
walk's `if (sheet_count >= kMaxTotalSheets) return false;`, the adopted-sheets
`break` and the three `++sheet_count` are removed. The document's own sheets and
the adopted sheets after them are all read. The script-facing cascade
(`src/js/DomStyleBindings.cpp`) needed nothing: `style_elements_of` never had a
count, which is why the two cascades disagreed.

**Measured:** against Chromium 158.0.0 (`build/reference`) on 19 December 2026,
beside the binary of this branch's base `b04dd26`, with
`tools/watch/try.sh /tmp/pr3/sheetspage`: 6 lines, 3 differ on the base and 0
with the change — **mended 3, LOST 0**. The three are `h255`, `h256` and `h299`
(20px on the base, 50px with it). A page of 300 `<style>` elements answers 50
for every one of the 300 in Chromium and here. `tests/suites/1230-a-document-reads-all-its-stylesheets.cpp`
holds the page, the 256/257 boundary, an adopted sheet after 300 document
sheets, and the agreement of `getBoundingClientRect().height` with
`getComputedStyle(...).height`; **it is red on the base at its line 35** and
green here. `make -j2 test` is 1093 engine suites green and 114 cross-origin
checks, 0 failures.

**What is still open:** nothing of this task's. The cost of a document's CSS is
a different matter, and is bounded where it is actually spent —
`StyleSheetCache`'s `kMaxExternalFetches` (128 fetches of a bounded size each).
An inline `<style>`'s text is in the document before any CSS is parsed, so
reading it costs a parse and no fetch; a page of 300 small sheets spends 300
parses, as a browser does.
