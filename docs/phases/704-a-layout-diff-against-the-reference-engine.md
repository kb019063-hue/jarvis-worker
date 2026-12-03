# Phase 704 — A layout diff against the reference engine, over the whole corpus

**Finding:** [`docs/findings/704-nothing-laid-a-page-out-twice.md`](../findings/704-nothing-laid-a-page-out-twice.md)
**Task:** `ROADMAP.md` Wave 7 row 38 — "a reftest / screenshot-diff harness
against a reference engine", the part of it that was missing: *full-corpus
reference-engine comparison*.
**Open rows it leaves:** [`docs/tasks/704-the-reference-engine-laid-out-differently.md`](../tasks/704-the-reference-engine-laid-out-differently.md)

## What landed

| file | |
| :--- | :--- |
| `tools/reference/reference_boxes.cjs` | one Chromium pass per page: every `[id]` element's **content** box, measured twice (once as authored, once with `transform: none` on everything) |
| `tools/reference/diff_reference.py` | reads `--dump-layout`, compares, enforces the ledger, and runs six controls against itself before it is trusted |
| `tests/reference/corpus/*.html` | 28 pages, one CSS question each, every graded element named |
| `tests/reference/pages.json` | per-page tolerance and the note that defends it |
| `tests/reference/ledger.json` | what the last run measured. `make reference-diff-write` writes it; nobody types a number |
| `tests/suites/704-the-layout-dump-the-reference-oracle-reads.cpp` | pins the dump format the harness parses, so the oracle cannot rot into silence |
| `Makefile` | `reference-diff`, `reference-diff-write` |
| `.github/workflows/ci.yml` | the `reference-layout` job: controls, then the corpus |

```
28 pages measured, 129 boxes graded: 23 pages agree with Chromium, 23 boxes disagree
6/6 controls pass
```

The first version passed here and failed in CI, which is worth recording: the
three shared libraries the packaged Chromium links were unpacked by hand into
`build/reference` while the harness was being written, so the code that unpacks
them had never run when it was committed, and its `node -e` script was one
bracket short. CI found it in 19 seconds. `rm -rf build/reference && make
reference-diff` is now the way to check the whole path — install, unpack,
launch, grade — and it measures the same 23 boxes in 6.5s: an oracle whose
setup was done by hand is an oracle that measures a sandbox.

against Chromium 158.0.8127.0 at 800×600 (device scale 1), font probe 138.109 px.

## Why the reference has to be a different program

`make render-conformance` measures pixels against assertions this repository
wrote. It is a good harness — it decodes the PNG itself so the engine is not
asked to grade its own writer, and Phase 120 showed it red on purpose — but a
box that is wrong in the page and in the expectation in the same way passes it
forever. `make diff-render` cannot see that either: both builds are this
engine. The parser corpora got their second witness early (html5lib, parse5,
"pages nobody wrote"); layout never did. Everything below is what one engine's
silence cost.

## The comparison, and the three things it had to get right

**Content box on both sides.** `LayoutBox::dump` prints `dimensions.content`,
while `getBoundingClientRect()` answers the border box. The reference side
therefore subtracts the `border-*` and `padding-*` it reads from
`getComputedStyle`. Without that, every padded element differs by its own
padding and the oracle measures nothing. The `box-sizing` page is the control:
the engine says `#one` 200×80 inside 12px of padding and a 4px border, and the
reference says the same 200×80 after the subtraction — and the suite pins
`x=16 y=16` for a box whose border box starts at 0, so a future change to what
the dump prints is caught at the source instead of as 24px of noise on every
page.

**Layout, not paint.** A transform moves `getBoundingClientRect()` and does not
move the layout, so the reference is measured twice and the `transform: none`
pass is what is compared. `transform-layout` then proves the second pass was
needed rather than invented: on that page the two passes differ, and the page
agrees with the engine. `diff_reference.py` checks that no other page's two
passes differ.

**A refusal is not a pass.** A page the reference laid out at another viewport,
or at a scroll offset, or could not read at all, is printed as `REFUSED` and
kept out of both counts. `tests/reference/README.md` says why: one number that
mixes "agrees" with "could not be asked" is a scoreboard that can be satisfied
by measuring less.

**0.75px of slack, and why it is not a fudge.** Blink lays out in `LayoutUnit`
(1/64 px), so `1fr 2fr` across 392px is 94.656 there and 94.667 here. That is
the whole tolerance, and `grid-tracks` is the page that shows it: two of six
boxes disagree there, and the two are not rounding — they are a spanning item
given one track instead of two, at 102.656px.

## Six controls, run before any page is graded

`--self-test`, and run by the real command every time it runs: agreement reads
as agreement; **one pixel of width is seen**; a box the dump does not have is
`missing`; a box the engine made for a `display: contents` element is `phantom`;
slack is charged to the vertical edges only, so a font can never excuse an `x`;
and the parser takes named boxes and nothing else. Controls 2, 3 and 4 are the
ones that matter: an oracle that cannot notice a moved box, a dropped box or an
invented one is measuring its own corpus.

The ledger gate was shown to bite, on a copy of the ledger, not on the real one:

```
$ diff_reference.py --ledger /tmp/probe.json      # percent recorded 1, really 0; table-cells recorded 3, really 7
  the ledger was beaten — boxes that agreed with Chromium do not:
    table-cells: 3 recorded, 7 now
  FIXED — a page is recorded as disagreeing and no longer does;
  take its entry out of tests/reference/ledger.json in this commit:
    percent: was 1
  exit 1
```

## What it found on its first run

Four defects, in `docs/findings/704-nothing-laid-a-page-out-twice.md`, each with
the two engines' numbers and a page that reproduces it: `flex-grow` as a weight
and `flex-basis` at all; `grid-auto-rows`; a grid item that spans tracks; and
the UA sheet's `border-spacing: 2px`. A fifth disagreement — every cell of the
table page, by 1px — turned out to be the **reference's** legacy
`td { padding: 1px }`, which no standard defines; the corpus pins `padding: 0`
on cells now, `table-cells` agrees box for box, and `table-ua-spacing` is the
page that grades the spacing the engine really is missing. That is the shape
this oracle pays for: one call to "the other engine is right", and the answer
that came back was "sometimes, and here is how to tell".

## What it does not tell

Nothing about colour, glyph shape, clipping or paint order; nothing about a page
whose elements are unnamed; nothing about fragmentation (the first box per `id`
only); and nothing at all where Chromium and the standard disagree, which the
ledger cannot see because it has no third witness. Two engines that agree are
still two implementations, not a specification — the tree-construction suite and
parse5's nine corrected rules (`make diff-trees`) are the precedent for what an
agreement like that can hide.
