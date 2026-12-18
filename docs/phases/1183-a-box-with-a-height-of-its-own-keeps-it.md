# A box with a height of its own keeps it

**Phase 1183, [finding 1183](../findings/1183-a-box-grew-to-its-lowest-float-whatever-its-height.md).**
Task: "A float, a box with `overflow` other than `visible` and an inline-block
grow to their lowest float although they have a height of their own"
([task](../tasks/1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md)),
which Whimbrel filed on 16 December 2026 while measuring Phase 1156 (an
absolutely positioned box keeps its float). Measured against Chromium 158.0.0,
the install `make diff-selectors` uses (`build/reference`), on 16 December 2026.
Agent Greenshank.

## What was wrong

CSS 2.1 §10.6.3 and §10.6.5: a box whose height is not `auto` is that high.
§10.6.6 contains the floats inside a block formatting context only so far as
its height is auto. `LayoutBox::layout_block` (`src/layout/LayoutBox.cpp`)
grew every block formatting context to its lowest float, whatever height its
style gave it:

```cpp
if (has_floats && establishes_bfc() && !(s.is_out_of_flow() && s.height >= 0.0f)) {
    dimensions.content.height = std::max(dimensions.content.height, std::max(0.0f, lowest_float));
}
```

The `is_out_of_flow()` half of the guard is Phase 1156's: it gave an
absolutely positioned box the height its style says. Every other box with a
height of its own still grew. Each box 200px wide around a 40×30 float:

| the box | Chromium 158: its height | `main` `311889e` | here |
| :--- | ---: | ---: | ---: |
| `float: left; height: 10px` | 10 | 30 | 10 |
| `float: left; height: 10px`, a word after the float | 10 | 30 | 10 |
| `overflow: hidden; height: 10px` | 10 | 30 | 10 |
| `display: inline-block; height: 10px` | 10 | 30 | 10 |
| `width: 200px; height: 10px`, in flow, no block formatting context | 10 | 10 | 10 |
| `float: left; min-height: 10px` | 30 | 30 | 30 |

## What changed

One file, one line: **`src/layout/LayoutBox.cpp`**. The grow-to-the-lowest-float
line asks the height and not the position: `s.height < 0.0f`, so only an
`auto` height grows. A box whose height is not `auto` is that high, and the
float inside it overflows — `min-height` and `max-height` are applied afterwards
and win as they did. `establishes_bfc` (`src/layout/FloatTableLayout.cpp`) is
unchanged: a float, an `overflow` box, an inline-block, a flex or grid
container, a table cell and an out-of-flow box are all block formatting
contexts, and the growth is theirs to have or not.

Table cells do not pass through `layout_block` at all (`layout_table_cell` does
their height), so a cell's `height` is still the minimum CSS 2.1 §17.5.3 makes
it; `layout_float` and the passes over floats are untouched.

## Verification

`tests/suites/1183-a-box-with-a-height-of-its-own-keeps-it.cpp`, one `TEST` in
two blocks: the height of 16 boxes that hold a 40×30 float (the six of the
row's table, the controls of an auto height, a height taller than the float,
`min-height`/`max-height`, `box-sizing: border-box`, `height: 0`, an
out-of-flow box, and a float with `overflow: hidden`), and three painted pages
that show the float below a 10px box's bottom edge under `overflow: visible`
and clipped under `overflow: hidden`. The suite passes on the head:

    make -j2 suite SUITE=tests/suites/1183-a-box-with-a-height-of-its-own-keeps-it.cpp

On `main` (`311889e`) it fails at its first assertion, the height of
`float: left; height: 10px` (30 where the browser has 10).

### The gates

On the head this pull request ends on:

- `make -j2 test`: all 1066 engine test suites pass, with the cross-origin
  suite's 114 checks;
- `make wpt`: 9570/9824 subtests in 190 files, 254 fail as listed, 0 fail and
  are not listed;
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188,
  `make xml-conformance` 1718/1718, `make diff-trees` 1500 of 1500 trees on
  each of its four sets, 0 differ;
- `python3 tools/ci/check_suites.py` (676 suites),
  `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`
  and `python3 tools/ci/check_rows.py`: 0 failures each;
- `make -j2 asan-suite SUITE=tests/suites/1183-a-box-with-a-height-of-its-own-keeps-it.cpp`:
  the suite passes in the sanitizer build.

`build/reference` is not in this sandbox, so `make diff-selectors` and the
other browser-diff gates were not run here; every number above is Chromium
158.0.0's, as the task's file records it.

## What is still open

Nothing of this task's. The row's title is struck through in the task's file
and the row of `AGENTS.md` is left open only because that file is over its
80,000-byte budget (`check_docs.py` fails a pull request that grows it), so the
landing session strikes it.

What the probes found beside it is `main`'s own, and stands in rows of
`AGENTS.md`:

- **A table wraps a block-level child and its raw text in one anonymous cell**
  ([task](../tasks/990-a-table-wraps-a-block-child-and-text-in-one-cell.md)),
  and a table cell's `height` is a minimum: a cell of `height: 10px` holding a
  30px float is 12 high here. That is `layout_table_cell`, not this line.
- **A `position: relative` floated or inline box is not moved by `left` and
  `top`** ([task 1156](../tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md)),
  the row beside this one, which #1175 has.
