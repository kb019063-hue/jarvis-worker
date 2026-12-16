# Phase 1161: an absolutely positioned box does not keep its float

**Task:** [docs/tasks/1151-an-absolutely-positioned-box-keeps-its-float.md](../tasks/1151-an-absolutely-positioned-box-keeps-its-float.md)
**Finding:** [docs/findings/1161-out-of-flow-a-float-is-no-float.md](../findings/1161-out-of-flow-a-float-is-no-float.md)
**Suite:** `tests/suites/1161-an-absolutely-positioned-box-does-not-keep-its-float.cpp`

The landing session found this on 16 December 2026 on the page that tried
#1129 (a generated box with no text that is positioned or floated has a box),
and it is older than #1129: `main` at `e259f78` answers so without it. CSS 2.1
§9.7: a box with `position: absolute` or `fixed` has the computed `float` of
`none`. The engine kept the declaration as the computed value and floated the
box, so the word beside it moved over: with `left: 300px; float: left` it
started at 40 where Chromium 158 has 0.

The row's table, measured again here:

| asked, the box `position: absolute; float: left; left: 300px; top: 40px; width: 40px; height: 30px` before the word | Chromium 158 | before this phase |
| :--- | :--- | :--- |
| a `<span>`: the left of the word; its computed `float` | 0; `none` | 40; `left` |
| a `::before` with `content: "x"`: the same | 0; `none` | 40; `left` |
| a `::before` with `content: ""` and `display: block`: the same | 0; `none` | 40; `left` |
| a `::before` with `content: ""`: the same | 0; `none` | 40; `left` (a box since #1129) |

## What changed

Three places, two of them the same rule:

- `StyleResolver::resolve_style` (`src/css/StyleResolver.cpp`), after the
  blockification of Phase 940: `if (style.is_out_of_flow()) style.float_type =
  FloatType::None;`. It is what the layout asks (`is_floated()`), so a box out
  of flow is no longer floated. It runs after blockification because that
  block asks `is_floated()` for a box that is not out of flow.
- `StyleResolver::resolve_pseudo_element`, the same line for a generated box,
  where the pseudo's cascade ends.
- `computed_value` (`src/js/DomStyleBindings.cpp`), a `float` branch beside
  `display`'s: the read path answers from the declarations, so it asks the
  computed `position` and answers `none` when that is `absolute` or `fixed`.

The declaration is untouched: `float: left` stays in `cssText` and in
`style.getPropertyValue('float')`, and a box that comes back into flow
(`position: static` over `absolute`) reads its float again.

## Verification

- The suite passes, alone and in `make -j2 test`: **1,043 engine suites** and
  the cross-origin suite's 114 checks.
- The page written for this phase, `ab` (65 lines, 15 cases: `position` ×
  `float` through an element, through a rule, and through `::before`; the
  word's left in each; a write over a live box; a copy), against Chromium 158,
  `main` at `97d3ec4` and this branch:

  ```
  ab: 65 lines; differ from the browser: main 17, with it 3; mended 14, LOST 0
  ```

  The 3 that remain are the word's left as a font metric: `9.6328125` here
  against Chromium's `9.640625`, which is no float's business.
- The smaller page `fl` (10 lines, the row's four cases and six declarations)
  is `main 7, with it 0; mended 7, LOST 0`.
- Conformance, as CI runs it: tree construction 1973/1973, DOM 678/678, URL
  1188/1188, XML 1718/1718, JS 1154/1158 (its floor), WPT 9570/9824 (254
  listed), `make diff-trees` 1,500 pages 0 differ — each the count `main` has.
  `make diff-xml` needs `lxml` and `make fuzz` the sanitizer build, neither of
  which this sandbox has; nothing here touches XML or the fuzzers' paths.

## Still open

The 15,361-line page `gp` of #1129 — where the 24 lost lines were counted — was
written under `/tmp`, which does not survive a session, so the counts above are
this phase's own pages over the same doors. A `::backdrop`'s `float` is not
asked: its computed `position` is the top layer's and nothing in the engine
writes a float to it. The word's left as a font metric is not this row's.
