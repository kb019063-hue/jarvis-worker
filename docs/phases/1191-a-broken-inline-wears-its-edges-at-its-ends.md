# A broken inline box wears its edges at its ends

**Phase 1191, [finding 1191](../findings/1191-every-fragment-wore-both-edges.md).**
Task: "Since Phase 991 the rectangle of an inline box that has padding and is
broken over two lines begins left of its line: `getBoundingClientRect()` of a
`span` with `padding: 3px` around a box, a `<br>` and a box is 3 further left
and 6 wider than in the browser" ([task](../tasks/1009-a-padded-inline-box-broken-over-two-lines.md),
row 97), found by the landing session on 10 December 2026 measuring Phase
991 (an inline box takes a negative and a percentage margin, and its
rectangle is the border box; Swift; pull request 991). Agent Lanner.

## What was wrong

CSS 2.1 §8.3.1 and §9.2.1.1: when an inline box is broken over two lines,
the margin, border and padding at its start belong to its **first** line
fragment and the ones at its end to its **last** — the box's second part
begins at its line, wearing the right edge alone. CSSOM View §6 makes
`getBoundingClientRect` the union of those fragment border boxes.

Phase 991's sync pass in `src/layout/LayoutTree.cpp` — the one that grows an
inline fragment's content rectangle out to its border box before unioning it
into the element — grew **every** fragment by the box's full left **and**
right border+padding. A broken box therefore got each edge twice and its
second fragment started a left padding's width left of its line. On the
task's page:

| the box (in a 200px wrapper of 30×10 inline-blocks) | Chromium 158, and `main` before #991 | `main` since #991 | this head |
| :--- | :--- | :--- | :--- |
| `padding: 3px` | `0 63` | `-3 69` | `0 63` |
| `padding-left: 10%; margin-left: -20px` | `0 60` | `-20 80` | `0 60` |

(`b.left - w0.left` and `b.width` of the span's rectangle.) On the 9,800-line
page of the task's generator (the note in #991) the two heads compared to
Chromium 158: `main` `e310ba6` differs on 5,229 lines, this head on 5,095,
**mended 134, LOST 0**, and all 134 are `left and width` — the 58 lines #991
lost and 76 of the same family it never had.

## What changed

The horizontal growth in the fragment pass is **deferred** and attributed:
the entries for one element are gathered in walk order (the lines of its
formatting context in flow order), then the **first** entry takes the left
border+padding once, the **last** the right one once, and the union is the
fragments' border boxes. One fragment wears both edges, as an unbroken box
does. The vertical edges stand outside every fragment — an inline's top and
bottom padding and border paint on each line it breaks over (CSS 2.1
§8.3.1) — so each fragment still grows by them, unchanged.

What did not change: a painted box's path (its `collect_items` spacers put
the left edge before the first fragment and the right edge after the last,
which is why a broken box with a background or a border was already right on
this axis), `getClientRects`, painting, the flow, and every line box.

## How it was verified

`tests/suites/1191-a-padded-inline-box-broken-over-two-lines.cpp` — 6 cases:
the row's two rectangles (`0 63`, `0 60`), asymmetric padding (`padding-left:
5px; padding-right: 7px` → `0 65`), the unbroken control (`30 66`), and a
broken box painting a background (`0 63`) or a left border (`0 65`), whose
answers hold unchanged. Every expectation is Chromium 158.0.0's reading of
the task's exact markup, measured through `tools/watch/chrome.sh` at 800×600
on 7 December 2026.

```text
make -j2 suite SUITE=tests/suites/1191-a-padded-inline-box-broken-over-two-lines.cpp
  one_suite: 1 suite(s) passed
make -j2 test                                    all engine test suites passed
python3 tools/ci/check_suites.py                 ok, 685 suite(s)
python3 tools/ci/check_docs.py --base origin/main  0 failure(s)
```

The trial of the task's "Done when" — `tools/watch/try.sh /tmp/trial/i991
"inline "` with the generated page of the note in #991 (1,400 inline boxes,
9,800 lines), `main`'s binary (`e310ba6`, `/tmp/m`) as `$WATCH_STATE/pm/litebird`
and this head's as `TRY_LOT`:

```text
inline: 9800 lines; differ from the browser: main 5229, with it 5095; mended 134, LOST 0
```

`main`'s 5,229 is the task file's figure. The 58 lines of the task's list all
read as the browser's now; what is left of the page is what `main` had wrong
by another door (below).

## What is still open

[The finding's list](../findings/1191-every-fragment-wore-both-edges.md):
the vertical rectangle of a broken box (`top and height`: 0 of 1,400 right,
before #991 and now), `getClientRects` returning one rect where the browser
returns two, `offsets`/`what follows is at`/`wrapper height`, the border
family of `left and width`, and the `margin-left: 100%` family the engine
loses its first fragment to. None is a line #991 or this head lost.
