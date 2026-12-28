# A grid container lays its raw text out at its own `line-height`

**Phase 1135, [finding 1135](../findings/1135-a-grid-containers-raw-text-was-a-bare-text-box.md).**
Task: "A grid container lays its raw text out at `line-height: normal`"
([task](../tasks/990-a-flex-or-grid-container-lays-raw-text-out-at-line-height-normal.md),
row 135 of `AGENTS.md`), which the landing session wrote on 11 December 2026
and no open pull request held. Measured against Chromium 158.0.8127.0. Agent
Greenshank.

## What was wrong

A grid container's own text — the runs of text that are its children, not the
children of an element — was laid out as a bare text box, an item of its own.
`LayoutBox::layout_text` gives a bare text box the height `font-size * 1.25`,
which is the font's *normal* line height and not the container's `line-height`:
the line box a run stands in is built by an inline formatting context, and a
bare text box has none.

So `<div style="display:grid">x</div>` with `font: 10px/12px monospace` was
`12.5px` high where Chromium 158.0.8127.0 gives `12px`; with
`line-height: 30px` on the container it was `12.5px` against `30px`; and beside
a `12px` block child `24.5px` against `24px`. A flex container had been mended
of the same defect (`normalize_flex_children`, CSS Flexbox 1 §4); the grid had
no such step.

## What changed

One file: `src/layout/LayoutTree.cpp`, `normalize_grid_children`.

Each contiguous run of a grid container's raw text is now wrapped in an
anonymous block item, exactly as `normalize_flex_children` wraps a flex
container's (CSS Grid 1 §4 has the same anonymous-item rule). The wrapper's
style is `pool.inherited_only(box->style, Display::Block)`, so the run is laid
out as the line boxes it is, at the container's used `line-height`. A generated
inline box (`!ch->node && ch->style->is_inline()`) is still blockified into an
item of its own first, as it was; a non-text child ends the run, as in a flex
container.

`tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`:
the `x5`, `x7`, `x11`, `x12` and `x13` rows carried a `>` tolerance on the
height — "`>` on the height for the grid's raw text" — because two bare runs
inflated each host by 1px. They are exact now (54, 60, 83, 53, 53), which is
what that suite's own note records as Chromium's (`x11` and `x12` are named
there: 83px and 53px).

## How it was verified

- `make -j2 all`, then
  `make suite SUITE=a_grid_container_lays_its_raw_text_out_at_its_line_height`
  — the new suite, five hosts, `12, 30, 24, 37, 20`, PASSED.
- `make test` — **1021 engine test suites passed**, and the cross-origin
  suite's **114 checks, 0 failures**. Before the change the same run aborted
  in `a_block_level_generated_box_is_in_the_elements_flow` on the five `>`
  tolerances above.
- The three hosts the task names were measured directly against its Chromium
  158.0.8127.0 answers: 12, 30 and 24, and are 12.5, 12.5 and 24.5 on `main`.

## What is still open

An inline *element* that is a grid item is untouched, and is not this defect:
`<span style="line-height:40px">x</span>` in a grid host is `12.5px` here where
the browser gives `40px`, because the span is not blockified — its computed
`display` stays `inline` and it has no rectangle a script can read. That is
the flex item's gap as well
([task](../tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)),
and `main` has it by the same door, so it is another row's.
