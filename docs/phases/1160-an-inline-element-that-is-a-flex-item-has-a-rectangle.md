# An inline element that is a flex item has a rectangle

**Phase 1160, [finding 1160](../findings/1160-the-inline-flex-item-was-left-the-inline-box-it-is-in-the-tree.md).**
The row "An inline element that is a flex item has no rectangle:
`getBoundingClientRect` is empty, `offsetWidth` is 0 and the computed
`display` is `inline`, for a `span` or an `a` in a flex container"
([task](../tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)).
The `span` of `nav { display: flex }` — the navigation bar, the commonest
page of it — had no box a script could read: `getBoundingClientRect`
`0 0 0 0`, `offsetWidth` 0, `getClientRects()` empty, the computed `display`
`inline`, where Chromium 158 blockifies the item (CSS Display 3 §2.7, CSS
Flexbox 1 §4, CSS Grid 1 §4) and gives it a rectangle beside the
container's other items.

## What changed

- **`src/layout/LayoutTree.cpp`**, `normalize_flex_children` and
  `normalize_grid_children`: an inline **element** child of a flex or grid
  container — in flow, not floated, and the only box of its element among
  the container's children — is blockified
  (`blockified_element_item`): the element's own style with
  `display: block`, the element's inline box kept as the child a block
  element's inline content is, so its text is laid out as line boxes and the
  geometry pass registers the item's border box for the element. That inner
  box sheds the box model it passes to the item — padding, border and
  margin are on the item once (`pool.inherited_only`), where the same style
  on both boxes measured a 10px-wider item than Chromium 158's. A `br` or a
  `wbr` is no item at all (`element_stays_in_the_text_run`): the browser
  keeps `a<br>b` of a flex column one anonymous item of two lines, the
  container 40px high, where the `br` as an item is a 400x20 box that makes
  it 60 — they stay the inline boxes they are, as `main` lays them, while
  their computed `display` still blockifies, as the browser reads it. An
  inline element whose build was split around block-level descendants
  (`inline_box_is_its_element_only_box`) is left as it was — its pieces are
  not items of their own. Text runs keep their anonymous-item wrapper; the
  generated-box path keeps its Phase 990 blockification; out-of-flow and
  floated children are not items and keep their boxes.
- **`src/js/DomStyleBindings.cpp`**, the computed `display` read path: an
  element child of a flex or grid container blockifies as the out-of-flow
  branch beside it already does — `inline` reads `block`,
  `inline-block`/`inline-flex`/`inline-grid`/`inline-table` their
  block-level forms (`element_is_flex_or_grid_item` asks the parent
  element's computed `display`, the element-side twin of
  `generated_box_is_item`). The comment there had named the gap: "for an
  element the engine has not blockified an item yet".
- **`tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`**:
  the `x8` and `x9` control pins were `h=>24` and `h=>61` — tolerances over
  `main`'s 24.5 and 61.5, written because Chromium 158 answers exactly 24
  and 61. This phase makes the engine's answers exact, so the pins hold the
  browser's numbers now.
- **`tests/suites/1160-an-inline-element-that-is-a-flex-item-has-a-rectangle.cpp`**:
  the row's table, on Chromium-158-measured markup: the span of a flex
  container and of an inline-flex one, a grid container's span (the row's
  "likely the same" — it is), two links beside each other, `b`, `i`, `em`
  in a row, the computed `display` of each, the offsets, one client rect,
  the item inside its container — and the controls `main` had right: a
  `div` item, a `span` with `display: block`, a `span` inside a block that
  is the flex item (still inline, in that block's line), a `span` in a
  plain block, an `inline-block` item blockified to a block. The watch's
  return of 16 December added its two: a `br` of a flex column is no item
  (the container 40px high as the browser's, where the item made it 60; the
  br's missing rectangle is the engine's own, in a plain block as well) and
  a `wbr` of a grid the same, and the element's padding on the item once
  (the padded span is its plain neighbour plus the 10px). The pages of the
  two trials are kept beside this phase
  ([probe-1160](../probe-1160/)): the row's page and the trial page `fx`,
  30 inline elements as items of five containers, alone and between others.

## The measurements

- **Chromium 158**, on the suite's exact markup
  (`tools/watch/chrome.sh`): the span of `display: flex` is `0 251 34.2 19`
  with `display: block` and one client rect; the engine answers the same
  widths to a tenth (34.2, 29.8, 29.1/29.2, 39.4, 10.7, 25.4, 43.5, 14.6)
  at its own 20px line-height — `main`'s own 19-versus-20, on the untouched
  controls too.
- **The row's page, graded three ways** (`tools/watch/try.sh`, main and the
  head against the browser): 33 lines, `main` 25 wrong, with it 18;
  **mended 7, LOST 0**. Suite 990's page, the same: its two controls
  mended, nothing lost.
- **The landing watch's trial page `fx`** (the same grader, the page kept
  beside this phase): 781 lines of 261 cases, `main` 590 wrong; the first
  head 254 wrong with 347 mended and 11 lost — a `br` an item of its own
  (400x20 in a column, the container 60 against the browser's 40), a `wbr`
  a box where the browser gives none — the returned head **212 wrong with
  378 mended and LOST 0**: the padding, border and margin of the item
  counted once (29.27 where 39.27 was measured, the border 23.27, the
  margin's item 19.27), the `br` and `wbr` back in the run of text. What is
  left wrong is `main`'s: the engine's br rectangle (none, in a plain block
  too), the text around a `wbr` in a grid as two anonymous items where the
  browser keeps one line (40 against 20), an `input` item 180 wide where
  the browser stretches it to 400, the 32px-font line, and the engine's
  sub-pixel 9.63 against the browser's 9.64.
- **The battery**, on this tree: `make -j2 test` — all 1,043 engine
  suites pass, with 114/114 cross-origin checks (suite 990's two lines move
  to the browser's exact answers, everything else unchanged);
  `make conformance` 1,973/1,973 (everyday 90/90); `make js-conformance` 1,154/1,158 (everyday 90/90, 0 crashes, 0 timeouts);
  `make dom-conformance` 678/678 (everyday 68/68); `make url-conformance` 1,188/1,188;
  `make wpt` 9,570/9,824 subtests, 254 as listed, 0 unlisted; `make xml-conformance` 1,718/1,718 (261 canonical forms, 2,585 documents); `make diff-trees`
  1,500 trees equal in each of its four runs; `make diff-xml` 4,000 documents, 0 DIFFER (13 where Expat and libxml2 disagree, this engine with Expat on 12 of them), 3,000/3,000 round trips.
- **test262**, the whole of `built-ins`, `language` and `annexB`
  (`--binary before=… --binary now=…`): 47,967 tests run, 830 skipped
  (modules), 39,185 pass before, 39,185 after — 0 gained, 0 lost.
- **The seven fuzz targets, on the plain build**: `fuzz_parser.py` 400 mutations, 0 findings; `fuzz_pipeline.py` 400 runs
  (150 HTML inputs through layout+render, 100 malformed/valid image cases),
  0 findings; `fuzz_xml.py` 600 mutations of 3,074 documents, 0 findings;
  `make fuzz-media` 2,400 cases clean; `make fuzz-color` 5,009 inputs,
  0 crashes; `make fuzz-brotli` 2,000 mutation inputs clean;
  `make fuzz-network` 57 curated cases and 150 mutations, 0 findings
  (`build-asan/litebird` is CI's, so `make fuzz` as one target cannot run
  here).
- **Time**: even. 12 alternating loads per binary of 20,000 rounds of
  `Reflect.ownKeys` of a flex container and two `getBoundingClientRect`
  reads — answers identical in the two builds — measure 321.3 ms against
  `main`'s binary and 335.8 ms here (medians; 253.8–532.3 and 226.0–448.3),
  within the 3–5% a binary is from itself; on the returned head the same
  bench is 216.9 against `main`'s 232.7. The change adds work only where an
  inline element child of a flex or grid container is blockified, and this
  bench has none..
- The suite passes alone and under `make -j2 asan-suite` with no ASan/UBSan
  findings (run after the push of this tree).

## What is still open

- Nothing of the row, and nothing of the two returns. A grid item's rectangle was "likely the same" — it
  is, and the suite asks it.
- The engine's 20px line-height against the browser's 19, and the sub-pixel
  width roundings (`a2` 29.1 against 29.2, `inner` 41.1 against 41.2), are
  `main`'s own, on the controls too, and belong to their own rows.
- An element whose inline build was split around block-level descendants is
  not one item here; the browser blockifies the element and lays one. No
  page of this row asks it, and the pieces' answers are what they were.
