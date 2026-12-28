# Phase 1263 — A line box's baseline is a whole pixel below its top

- **Finding:** [1263 — The line box kept the face's fractional baseline](../findings/1263-the-line-box-kept-the-faces-fractional-baseline.md)
- **Task:** [A line box that holds an atomic inline is taller than Chromium's: the strut's descent is the font's own](../tasks/990-a-line-box-with-a-tall-atomic-inline-is-taller-than-chromiums.md)
- **Suite:** `tests/suites/1263-a-line-box-with-a-tall-atomic-inline-is-chromiums.cpp`
- **Pull request:** `#1263`
- **Date:** 2026-12-20

## What the row asked

`<div>x<span style="display:inline-block;height:20px"></span></div>` in
`font: 16px/20px monospace` was `24.46px` high here and `25px` in Chromium
158.0.8127.0; at `10px/12px` an inline-block `10px` high was `12.54px` against
`13px`. The row read the line box's strut: `15.54px` above the baseline and
`4.46px` below it, where the browser has `15px` and `5px`.

## What changed

`FontRenderer::css_baseline_offset` is the one place layout and the painter
both ask where a line's baseline is; it answered the face's fractional
ascent plus half the leading. Chromium's face metrics are whole pixels — its
strut at `16px/20px` is 15 above the baseline and 5 below, and the sum is the
line height either way — so the answer did not change any line that holds text
alone (`20px` and `20px`), only the descent under a box that sits on the
baseline with nothing of its own below it.

The offset is a whole pixel now (`std::floor`). Nothing else moved: the
ascent and the descent the face reports (`em_ascent_descent`) are the same
numbers, and so are the decoration lines, which are placed from them.

## Measurements

One page, seven hosts, read two ways: `tools/reference/reference_boxes.cjs`
against Chromium 158.0.8127.0 (the browser is already installed under
`build/reference`, so this needs no network), and `build/litebird
--run-script` reading `getBoundingClientRect()`. Each cell is
`height@y` — a host that keeps its height and moves its neighbour is a
failure too.

| the host | Chromium 158 | before | now |
| :--- | :--- | :--- | :--- |
| `16px/20px`, `x<span style="display:inline-block;height:20px">` | `25@0` | **`24.4609@0`** | `25@0` |
| the same at `line-height: 21px` | `25@25` | **`24.9609@24.4609`** | `25@25` |
| the same at `line-height: 19px` | `24@50` | **`23.9609@49.4219`** | `24@50` |
| the same at `line-height: normal` (19px) | `24@74` | **`23.9609@73.3828`** | `24@74` |
| `10px/12px`, `x<span style="display:inline-block;height:10px">` | `13@98` | **`12.5381@97.3438`** | `13@98` |
| an inline-block with text of its own | `20@111` | `20@109.8818` | `20@111` |
| `overflow: hidden` on an inline-block with text | `25@131` | **`24.4609@129.8818`** | `25@131` |

`line-height: normal` is 19px for this face (phase 1198), so it is the 19px row
again; the browser agrees on both. The `y` the row starts at is in the same
table because a line that is half a pixel too tall moves every box after it:
before, the last host started at `129.88` where the browser starts it at `131`.
The suite asserts all fourteen numbers.

The four line-heights are what chose the fix: at `21px` the browser's line is
still 25 (so the descent is `line-height` less a whole-pixel baseline), which a
baseline carried at the face's `15.54 + 0.5` would have made 25.46.

The painter's `DrawTextCommand::baseline_offset` for the `16px/20px` monospace
line is `15.0` where it was `15.5391`; the suite asserts that as well, since
layout and paint must not disagree about where the baseline is.

- `make test`: **1,122 suites, all passed**, cross-origin 114 checks, 0
  failures, on the commit before this one.
- `make diff-values` 200 cases / 5,626 answers; `diff-computed` 2,646 (36
  excluded); `diff-rules` 7,706; `diff-style-api` 4,340 (73 excluded) — no
  disagreement, no new exclusion, every ledger exact.
- `make reftests`: 101 pairs painted apart, every one of them on the ledger;
  exit 0. `make render-conformance`: 82/83 and 41/41 pages match, 45,016
  canvas checks agree.
- `make reference-diff`: 36 pages, 321 boxes graded, **0 boxes disagree with
  Chromium 158.0.8127.0** — the oracle the page above was measured with,
  asked of the corpus nobody here wrote the expectations for.
- `make -j2 asan-suite SUITE=tests/suites/1263-…`: 1 suite, passed, each
  alone.
- One suite of an earlier phase asked the baseline with its own copy of the
  arithmetic (`tests/suites/217-text-decoration-lines.cpp`); it asks
  `css_baseline_offset` now, which is the number the paint uses.

## Still open

Nothing of this row's question: the six hosts above are the row's three and
the readings beside them. A baseline that is a whole pixel is one rule for
every line, so a page that set a `line-height` whose half-leading is not a
whole pixel moves with it — which is what the browser does too, and what the
reference pages in CI grade.
