# A generated run keeps its `white-space`

**Phase 1217, [finding 1217](../findings/1217-a-generated-runs-text-was-always-collapsed.md).**
Task: "An inline generated box collapses the text that `white-space: pre`
keeps" ([task](../tasks/990-an-inline-generated-box-collapses-white-space-pre-text.md),
row 130), found while measuring Phase 990 (a block-level generated box is in
the element's flow) on 9 December 2026: Phase 990 gave the block-level
generated box the three cases a text node goes by and left the inline run
collapsing. Agent Lanner.

## What was wrong

`generated_box`'s inline branch in `src/layout/LayoutTree.cpp` sent every
`::before`/`::after` run's text through `collapse_whitespace`, whatever the
box's `white-space` said. A text node of an element is not treated so —
`build_boxes` asks its parent's `preserves_spaces()`/`preserves_newlines()`
first — and since Phase 990 neither is a block-level generated box. In a
300px block of `font: 10px/12px monospace`, on the merge base `8e5b25a1`:

| `#gen::before { content: "a\A b"; … }` | Chromium 158.0.8127.0 | `main` | this head |
| :--- | :--- | :--- | :--- |
| `white-space: pre` | 24 | 12 | 24 |
| `white-space: pre-wrap` | 24 | 12 | 24 |
| `white-space: pre-line` | 24 | 12 | 24 |
| `white-space: normal` (control) | 12 | 12 | 12 |

(height of the host div; the content's `\A ` is one kept newline.) The
doubled spaces went the same way sideways: `content: "a  b"` on a
shrink-to-fit host is 4 letters wide with `pre` and 3 with `normal`, and
`main` collapsed both to 3.

## What changed

The inline branch now lays its text out by the same three cases the
block-level box below it and a text node go by (CSS Text 3 §4.1):
`preserves_spaces()` (`pre`, `pre-wrap`) keeps spaces and newlines
(`normalize_preserved_newlines`), `preserves_newlines()` alone (`pre-line`)
keeps the newlines and collapses the spaces
(`collapse_spaces_preserve_newlines`), anything else collapses both. The
white-space is the generated box's own computed one — set on the pseudo or
inherited from its host, as CSS Pseudo-Elements 4 §2 has it. Nothing else
moved: the text node's path, the block-level box's path, and the way a kept
newline becomes a line break are as they were.

## How it was verified

`tests/suites/1217-an-inline-generated-box-keeps-white-space-pre-text.cpp` —
13 cases: the row's three heights (24), three kept newlines (36), `pre-line`
collapsing its spaces (24), the `::after` box (24), the two controls (12),
the kept spaces sideways (4, 3 and 5 letters, against the engine's own
measured advance), and the two inherited-`white-space` doors. Every
expectation is Chromium 158.0.8127.0's reading of the same markup through
`tools/watch/chrome.sh` at 800×600 on 17 December 2026, the widths in
letters rather than pixels (the engine rounds the monospace advance a
hundredth under Chromium's — 24.08 where the browser says 24.09 — as it
does for every width of this font; `main` answers the same).

```text
make -j2 suite SUITE=tests/suites/1217-an-inline-generated-box-keeps-white-space-pre-text.cpp
  one_suite: 1 suite(s) passed
make -j2 test                                    all 1090 engine test suites passed
python3 tools/ci/check_suites.py                 ok
python3 tools/ci/check_numbers.py                0 failure(s)
```

The trial (`tools/watch/try.sh /tmp/trial/i130 "gen "`, 14 lines: the eight
hosts, a `white-space: pre` text node and its collapsed twin as controls,
the block-level generated box of Phase 990, and the three width hosts;
`main`'s `8e5b25a1` as `$WATCH_STATE/pm/litebird`, this head as `TRY_LOT`):

```text
gen: 14 lines; differ from the browser: main 8, with it 2; mended 6, LOST 0
```

The 6 mended are the row's collapsed cases; the 2 left are the advance
rounding above, which `main` shares.

## What is still open

Nothing of this row's question. The generated-box neighbours are their own
rows: the run takes no padding or border (row 120), its text is not joined
to the text after it at a line break (row 121), and its used size is not
answered for `counter()` content (row 131).
