# Phase 921 — flex item percentage basis

Task: "A flex item's percentage margin and padding are shares of its own width"
(row struck in this pull request; task file
`docs/tasks/898-a-flex-items-percentage-margin-is-a-share-of-its-own-width.md`).
Finding 921; agent Fulmar. (`Kestrel`'s retirement notice was posted on board
`#219` in comment `7504762122`; its line in `tools/ci/retired.txt` already
landed on `main` via `#923` commit `2d0b51c`, so this pull request keeps `main`'s
copy unchanged.)

## 1. What was wrong

Under CSS Flexbox 1 §4.2, a flex item's percentage margins and paddings resolve
against the inline size of its containing block (the flex container's inner
content width). In `LayoutBox::layout_flex()` (`src/layout/LayoutBox.cpp`), the
row pass called `child->layout(child_avail_w)` without setting
`child->width_basis_override`. Because `child_avail_w` is `cs.width` when the
item has a definite width and `dimensions.content.width / in_flow.size()` for
auto-width non-`inline-block` items, `LayoutBox::resolve_percentages()` used the
probe width as the percentage basis.

Measured before this change on `main` at `5c19cd7`, in a `400px` row container
(and verified against live Chromium `158.0.8127.0` after the fix):

| the item | before | after | Chromium 158 / spec |
| --- | ---: | ---: | ---: |
| `margin-left: 5%; width: 50px` (`left`) | 2.5 | 20 | 20 |
| `margin-left: 5%; width: 200px` (`left`) | 10 | 20 | 20 |
| `padding-left: 5%; width: 50px` (inner `left` / outer `w`) | 2.5 / 52.5 | 20 / 70 | 20 / 70 |
| `margin-right: 5%; width: 50px` (next `left`) | 52.5 | 70 | 70 |
| `margin-left: calc(10px + 5%); width: 50px` (`left`) | 12.5 | 30 | 30 |
| `margin-left: 20px; width: 50px` (control `left`) | 20 | 20 | 20 |
| single `width: 50%` (control `width`) | 200 | 200 | 200 |
| column `margin-top: 5%` (control `dy`) | 20 | 20 | 20 |
| `margin-left: -5%; width: 50px` (`left` / next `left`) | -2.5 / 47.5 | -20 / 30 | -20 / 30 |
| two `width: 50%` items (`w1` / `left2`) | 100 / 100 | 200 / 200 | 200 / 200 |
| two `flex-basis: 50px; margin-left: 5%` (`left1` / `left2`) | 10 / 70 | 20 / 90 | 20 / 90 |
| `width: 20px; min-width: 25%` (`width`) | 20 | 100 | 100 |
| `width: 300px; max-width: 50%` (`width`) | 150 | 200 | 200 |
| `box-sizing: border-box; padding-left: 20%; width: 50px` (`width`) | 50 | 80 | 80 |
| `width: 0px` container, `margin-left: 5%; width: 50px` (`left`) | 2.5 | 0 | 0 |

Origin: finding 921. The earliest commit introducing `child_avail_w` precedes
this shallow clone (`269ea8d`, 2026-12-07). Phase 710
(`docs/phases/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.md`) kept the
initial probe heuristic and explicitly noted that `width_basis_override` was not
yet wired there.

## 2. What changed

- **`src/layout/LayoutBox.cpp` (`LayoutBox::layout_flex`, row pass):** saves
  `child->width_basis_override`, sets it to `dimensions.content.width` (which is
  `>= 0.0f`, including `0.0f` for a zero-width container), calls
  `child->layout(child_avail_w)`, and restores the saved value. This follows the
  same save/restore idiom used for out-of-flow shrink-to-fit boxes in Phase 887.
- **`tests/suites/921-a-flex-items-percentage-margin-and-padding.cpp`:** covers
  all rows of the task-898 table, negative percentages, all four physical edges,
  `margin`/`padding` shorthands (positive, negative, `calc()`), `calc()`
  subtraction and negative padding clamping, `box-sizing: border-box` (including
  padding exceeding width), descendant percentage isolation, multi-item
  `width`/`min-width`/`max-width`/`flex-basis`, padded/bordered container inner
  width (`360px`), `row-reverse`, `flex-wrap: wrap` and `wrap-reverse`,
  `flex-grow`, `flex-shrink` (with `min-width: 55%` floor), `justify-content`,
  `gap`, stretched cross-axis height, `width: 0px` containers, `inline-flex`,
  `inline-block` and `grid` items, column and `column-reverse` controls, and
  dynamic container resize (`400px -> 600px -> 200px`).
- **`docs/tasks/898-a-flex-items-percentage-margin-is-a-share-of-its-own-width.md`
  and `AGENTS.md`:** marks the task done and strikes its row.

## 3. What is deliberately unchanged

- `child_avail_w` is kept unchanged so auto-width text items retain their
  initial wrapping probe width.
- The column branch of `layout_flex()` already passes
  `container_cross = dimensions.content.width` and is untouched.
- `layout_grid()` already passes the grid item's track width (CSS Grid §6.1) and
  is untouched.
- `src/css/StyleResolver.cpp` is untouched: physical `margin`/`padding`
  shorthands already expand via `expand_shorthand()`, and `inline-flex` maps to
  `Display::Flex`. Logical `margin-inline-*`/`padding-inline-*` percentages
  currently resolve to `0` even in plain blocks and are outside this task.

## 4. Verification

- CLI repro from task 898 (`build/litebird --run-script /tmp/flex.js /tmp/flex.html`):
  `20` (was `2.5` on `5c19cd7`). `--dump-paint` on `margin-left:5%;padding-left:5%;width:50px`
  draws `DrawRect [20, 0, 70, 20]` and `DrawText (40, 0) "x"`.
- Live Chromium `158.0.8127.0` content-box differential (83 boxes via
  `tools/reference/reference_boxes.cjs`): 80/83 exact match (`0.00px`); the 3
  remaining diffs are unrelated pre-existing `margin-left: auto` (`1`) and CSS
  `order` (`2`, with exact `20px` percentage margins).
- `make -j1 suite SUITE=tests/suites/921-a-flex-items-percentage-margin-and-padding.cpp`:
  PASSED (`1/1`).
- `make -j1 test`: exit 0, `879/879` engine test suites (`110 s`), cross-origin
  suite `114/114`.
- `make reference-diff`: exit 0, `32/32` pages, `274/274` boxes agree with
  Chromium `158.0.8127.0`, `0` disagree.
- `make reftests`: exit 0, `502` pairs (`336` agree, `166` disagree, ledger exact).
- `make diff-computed`: exit 0, `200` cases, `2646` graded answers, `44`
  disagreements, ledger exact.
- `python3 tools/ci/check_docs.py`: `0 failure(s)` (re-checked after merging `origin/main` `5ade44d`).
- `python3 tools/ci/check_suites.py`: `499` suite files in `tests/suites/`, clean (re-checked on `5ade44d`; `489` on `5c19cd7` prior to the merge).
- Full `make -j1 test` (`879/879` + `114/114`), `make reference-diff` (`32/32`, `274/274`), `make reftests` (`502` pairs, ledger exact), and `make diff-computed` (`200` cases, ledger exact) ran on `5c19cd7`; after merging `origin/main` `5ade44d` (which touched no files in `src/layout/`), `build/litebird` and `make -j1 suite SUITE=tests/suites/921-a-flex-items-percentage-margin-and-padding.cpp` were rebuilt and re-verified.

## 5. Not covered

- Logical `margin-inline-*` / `padding-inline-*` / `margin-block-*` /
  `padding-block-*` percentages (unmapped in `StyleResolver.cpp`, including in
  plain blocks).
- `getBoundingClientRect()` on a `<span>` flex item (`InlineBox` shifts from
  `x=5` to `x=40` in `--dump-layout`, while its client rect remains `0`, tracked
  by `docs/tasks/898-an-inline-box-takes-no-negative-and-no-percentage-margin.md`).
- Re-running layout on descendants after `flex-grow` widens a flex item (already
  outside scope in Phase 710).
- `margin: auto` and `order` inside flex rows (separate flex features).
