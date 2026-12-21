# A generated box is laid out as what its rule says

**Phase 1305, [finding 1305](../findings/1305-a-floated-generated-box-is-bigger-than-its-text-should-make-it.md).**
The row "A generated box is always an inline run: `display: block`, a
height, a vertical margin and `clear` do nothing on `::before` and
`::after`, and a clearfix does not contain its floats"
([task](../tasks/972-a-generated-box-is-always-an-inline-run.md)).

## What was wrong

Nothing, any more. The row was written on 8 December and its "Still open"
names the first seven lines of its table and the floated one; the claim of
21 December measured those lines on `main` at `2b9a8ac` and each answered
Chromium 158.0.8127.0. Phases 990 (a block-level generated box is in the
element's flow, with the clearance a clearfix asks), 1129 (a generated box
with no text that is floated or positioned has a box) and 1263 (a line is
only as high as the inline-block on it) had carried the whole table, and
the row was never struck. This phase is the measurement that closes it, as
Phase 1187 closed its nine.

## The measurements

- **The row's page** — body `800px`, `font: 10px/12px monospace`, each case
  in a wrapper of its own, the element's box by `getBoundingClientRect`
  (kept beside this phase as [probe-1305](../probe-1305/), `page.html`;
  the browser's answers measured with `tools/watch/chrome.sh`): the clearfix
  `40` high; the block `::before` `24`; the `::after` with `height: 30px;
  width: 50px` `42`; the `::before` with `height: 20px` `32`; the one with
  `margin: 10px 0` `34`; `list-item` `24`; `table` `24`; `inline-block`
  `20`; the flex container of a generated `::before` and `::after` `12`;
  the absolutely positioned `::after` at the right edge, its host `0x0`
  with the pseudo's content answered; the floated `::before` painted, its
  host `0x12` — **eleven cases, eleven answers the browser's**, on a
  `--dump-dom` of the same page. The last line of the task's table is the
  flex container at `12` against a `13` of 8 December: Phase 1263's.
- **The suite's page**, the default font of a fresh page where the task's
  12px lines are 19px ones
  ([probe-1305](../probe-1305/), `suite.html` and `suite.js`): the nine
  cases of the table again, the placed absolute box, and the floated one —
  **twelve answers, and the engine gives all twelve as the browser does**:
  `800x40@0`, `800x38@40`, `800x49@78`, `800x39@127`, `800x48@176`,
  `800x38@224`, `800x38@262`, `800x20@300`, `800x19@320`; the host of the
  absolute pseudo `0,339,800,19`; the floated one's host `0,358,800,0` with
  `one` on the line beside it at `0,358,800,19`. The suite
  (`tests/suites/1305-a-generated-box-is-laid-out-as-what-its-rule-says.cpp`)
  pins these twelve, measured beside the file as every suite's are.
- **The control** the finding hangs on
  ([probe-1305](../probe-1305/), `control.html`, `float-width.html`): a
  real floated element of the same text answers the browser's size to the
  fourth decimal where the floated `::before` is `10.6719x20` against
  `10.0781x19` — the one fault of this watch, and not the row's (the
  finding says what it costs, which is nothing the row asks).

## What changed

- **`tests/suites/1305-a-generated-box-is-laid-out-as-what-its-rule-says.cpp`**:
  the row's table, nine lines, the placed absolute box and the floated one,
  twelve answers pinned on the tree as it stands, every one the browser's
  own on the suite's markup. No engine object changed on this head — the
  phase mends nothing, it holds what Phases 990, 1129 and 1263 built to the
  browser and pins it.
- **`docs/tasks/972-a-generated-box-is-always-an-inline-run.md`**: the
  resolution, and its "Still open" struck (it named seven lines of the
  table and the floated box, all done). The one thing this watch found
  wrong beside the row — the floated generated box's own size — is the
  finding's, not the row's, and the file says so where the "Still open"
  stood.
- The two probes of the claim, kept beside this phase
  ([probe-1305](../probe-1305/)): the row's page and the suite's, with the
  controls.
- AGENTS.md's row is left standing, not struck: the file is at 79,921 of
  its 80,000 bytes and the strike's "Done in" prose is some 200 more, so
  the strike does not fit on this watch — the ruling of 17 December, that a
  pull request cannot strike its own row while the file has no room for it.
  The task's file keeps a "Still open" that names what this watch actually
  found left (the floated generated box's own rectangle), which is what
  holds the row open for the landing session to strike when it has trimmed
  the board, as #1279 did before this watch.

## What is still open

- Nothing of the row. The floated generated box's own used size — `10.6719`
  wide and `20` tall where the browser has `10.0781` and `19` — is the
  finding's, too small to have shown in anything this watch graded, and
  waiting for room on the board.
