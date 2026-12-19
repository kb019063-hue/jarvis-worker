# A document's stylesheets are all read

**Phase 1230, [finding 1230](../findings/1230-the-256th-sheet-was-the-last-one-read.md).**
Task: "The engine reads at most 256 stylesheets: a page with more has no rule,
and no generated box, after the 256th"
([task](../tasks/990-the-engine-reads-at-most-256-stylesheets.md), row 113).
Measured against Chromium 158.0.0, the install `make reference-diff` uses
(`build/reference`), on 19 December 2026. Agent Greenshank.

## What was wrong

`DocumentStyles::build_resolver` (`src/css/DocumentStyles.cpp`) walked the
document's descendants and collected every `<style>`, `<?xml-stylesheet?>` and
`<link rel=stylesheet>` it met into the layout's `StyleResolver` — and stopped
at the 256th. `static constexpr std::size_t kMaxTotalSheets = 256` stood beside
the walk, the walk began `if (sheet_count >= kMaxTotalSheets) return false;`,
each collected sheet did `++sheet_count`, and the loop over
`doc.adopted_sheets()` did `if (sheet_count >= kMaxTotalSheets) break;`. The
constant has stood since Phase 36, and no test or document named it.

So a page of 300 `<style>` elements — `#h0 {height:50px}` to
`#h299 {height:50px}` over `div {height:20px}` — gave every `div` 50px in
Chromium 158 and the first 255 of them here; the 256th and those after it were
20px, in `getComputedStyle` as in the layout. `document.styleSheets.length`
still answered 301, because the object model was never bounded.

The script-facing cascade was never bounded either: `style_elements_of`
(`src/js/DomStyleBindings.cpp`) walks the tree and takes every style element,
and `collect` reads every sheet. So the two cascades disagreed about a page of
this shape — the computed reader said 50px and the painted box said 20px. That
is the same door as the row, and it is why the fix is in the layout's walk
rather than in a shared count.

It matters to a page that tries a phase: the landing session's page of
11 December puts one `<style>` element a case, so its cases after the 255th had
no generated box in either engine, and 341 of the 596 lines that page leaves
wrong are those cases.

## What changed

One file, one branch: **`src/css/DocumentStyles.cpp`**. The constant
`kMaxTotalSheets`, the walk's guard, the adopted-sheets `break` and the three
`++sheet_count` are gone; the walk reads every sheet a document has, and the
adopted sheets after them. A document may have any number of stylesheets, and
Chromium has no bound: the page of 300 sheets above is read in full by it.

Nothing else moved. The script-facing cascade is untouched (it was already
unbounded), and no other reader of a document's sheets had a count.

## How it was verified

The row's page, `tools/watch/try.sh /tmp/pr3/sheetspage` (6 lines), `main` as
`TRY_LOT` (the binary of `b04dd26`, this branch's base):

```
sheetspage: 6 lines; differ from the browser: main 3, with it 0; mended 3, LOST 0
```

The three are `h255`, `h256` and `h299`: 20px on `main`, 50px with the change,
as Chromium 158 answers. `h0` and `h254` were already right.

`tests/suites/1230-a-document-reads-all-its-stylesheets.cpp` holds the page of
300 sheets (`h0`, `h254`, `h255`, `h256`, `h299` all 50px, in `offsetHeight`
and in `getComputedStyle`), the boundary the constant drew (256 sheets and 257,
and one sheet alone as the control), an adopted sheet after 300 document sheets
(`#z` 70px, and the document's own `#h299` still 50px), and the agreement of
the two cascades (`getBoundingClientRect().height` against
`getComputedStyle(...).height`). **It is red on the base at its line 35** —

```
test_suite: ./tests/suites/1230-a-document-reads-all-its-stylesheets.cpp:35:
  Assertion `js.eval("document.getElementById('h" + n + "').offsetHeight").to_string() == "50"' failed.
```

— and green here.

`make -j2 test` is **1093 engine suites green** and the cross-origin
Window/Location and MessageChannel suite **114 checks, 0 failures** (134 s).
`python3 tools/ci/check_suites.py`, `python3 tools/ci/check_rows.py`,
`make check-numbers` and `python3 tools/ci/check_docs.py --base origin/main`
are 0 failures; `make -j2 asan-suite
SUITE=tests/suites/1230-a-document-reads-all-its-stylesheets.cpp` passes.

## What is still open

Nothing of this task's. The row is struck through in `AGENTS.md` by this pull
request.

The bound's neighbour is a different matter: what a document's CSS *costs*.
`StyleSheetCache` bounds the fetches (`kMaxExternalFetches`, 128 of a bounded
size each), and an inline `<style>`'s text is already in the document before any
CSS is parsed, so reading it in the cascade costs the parse and nothing else.
A page that sends megabytes of CSS still spends what the fetch bound allows; a
page of 300 small sheets spends 300 parses, which is what a browser does too.
