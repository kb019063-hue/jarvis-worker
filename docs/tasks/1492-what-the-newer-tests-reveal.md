# What the newer WPT files reveal, now that they are vendored

Task: the copy of 27 December (`4ad746aa5690`) added fifteen failing subtests that
the copy of 14 November did not ask about. They are listed with a reason in
`tests/wpt/expected-failures.txt`; this task is to take them off it.
Files: `src/css/CssParser.cpp` (the `flex` shorthand), the grid computed-value path,
`src/dom/Node.cpp` (`normalize()`), `tests/wpt/expected-failures.txt`, `Makefile`
(`WPT_FLOOR`)
No phase, no finding: filed by Phase 1492 as the work its re-vendor uncovered.

## Three pieces, in the order they are worth doing — one of them is done

**Done in Phase 1572** (and in #1572): the lone surrogate in a URL, which was the
fourth of the defects this file listed and is not one of the three below — the
URL parser's input is a scalar value string, so an unpaired surrogate in it is
U+FFFD. Six rows came off the list and the suite reads 19,618 of 20,800. It was
the one that could be taken at once: `src/net/UrlParser.cpp` was claimed by
nobody, while the two files the three below live in were held by other pull
requests on 28 December.


1. **`flex-negative-number-accepted` (5 rows) and `flex-component-after-length-accepted`
   (3 rows)** — one file, `flex-invalid.html`, two defects in the `flex` shorthand's
   parsing: a negative `<number>` is accepted for `flex-grow`/`flex-shrink`, and a
   component after a `<length>` or `auto` is accepted *and reordered* (`1 3px 2` becomes
   `1 2 3px`). The second says the parser checks order and not grammar, which is worth
   looking at for its own sake: the same code path decides other shorthands.
2. **`normalize-descendants-after-siblings` (1 row)** — `Node::normalize()` merges the
   sibling run at its own level before recursing; the specification's algorithm is
   depth-first, and the newer test reads the difference through mutation records. Small,
   self-contained, and the other two subtests of that file already pass.
3. **`grid-resolved-tracks` (6 new rows, 177 already listed)** — the largest bucket in
   the suite and not a new defect: `getComputedStyle` answers a grid track list with the
   specified functions instead of the resolved sizes. Taking rows off this word is a
   real piece of layout work; whoever starts it should read the 177 rows first, because
   they are one mechanism and a fix will move many of them at once and raise the floor
   by an amount nobody has predicted.

## Also open, and found on the way — **amended**

`ARCHITECTURE.md`'s Known gaps, item 9, was stale in two ways, and this is the record of why
the obvious remedy was the wrong one, and of what was done instead.

**The figure.** It quoted **10,136 / 10,390 across 208 files**, the ledger's row on 25 December,
which #1458 amended to. `docs/metrics.json` then said **12,211 / 12,768**, then **12,082 /
12,630** after Phase 1440, and says **19,612 / 20,800 across 507 files** since the pin moved
(Phase 1492) — so the clause had been overtaken three times in three days, and it pointed at a
ledger row that no longer held those numbers.

**The directory list, which was the sharper half.** Item 9 named seven suites (`dom/nodes`,
`domparsing`, `encoding`, `css/css-flexbox`, `css/css-grid`, `streams`, `fetch/api/response`)
and said `make wpt` runs those "not the three directories first vendored". The suite runs
**nine**: `dom/events` joined in Phase 1440 and `url/` in Phase 1457. That is the same species
of contradiction #1443 was filed for — a frozen clause stating what the tree no longer does —
and it is a fact about the suite, not a number, so it does not go stale on a schedule.

**Why not markers.** The tempting fix is to put item 9's figures behind
`tools/ci/check_numbers.py`'s marker form and let `make metrics` refresh them. It does not work
and the tool says so, twice: `DOCUMENTS = (README, ROADMAP)` at `tools/ci/check_numbers.py:116`,
with the comment "*ARCHITECTURE.md and AUDIT.md are frozen append targets, and a phase row
quotes the figures of its own day*", and `docs/rules/files.md`: "*A number without a marker is
history — a phase write-up quoting the figure of its own day — and history is left alone.
`ARCHITECTURE.md` and `AUDIT.md` are frozen append targets, so their rows are not marked
either.*" A marker in a frozen document would refresh nothing, silently — `check_numbers.py`
calls that failure mode worse than an unmarked figure, in its own comment on `LOOKS_LIKE_MARKER`.
A frozen document that quotes a measurement is allowed to be out of date; a frozen document that
names the wrong corpus is not.

**What the amendment did.** Item 9 now names the nine suites that run, with the phases that
added the last two, and quotes the ledger's row as it stands — **19,612 of 20,800 subtests
across 507 files**, measured 28 December 2026 — because the clause's number is a *pointer* to
`docs/metrics.json`, and a pointer that disagrees with the thing it points at is the
contradiction this list exists to end. It also says where the live figure is kept: the
web-platform-tests row of `README.md`, which `tools/ci/check_numbers.py --write` refreshes
from the ledger, and which is marked; this row is not marked, and is the measure of its own
day.

## Follow-up: done in #1557

An amendment pull request naming `ARCHITECTURE.md` and this task file: item 9's seven
directories become nine (`dom/events` since Phase 1440, `url/` since Phase 1457), and its
figure is the ledger's row with its date, with the live figure's home named. Not markers — see
above.

**#1557** did it: `ARCHITECTURE.md`'s item 9 now names the nine suites that run and quotes
`docs/metrics.json`'s row as it stands — **19,612 of 20,800 subtests across 507 files**,
measured 28 December 2026, the measure Phase 1492's re-vendor took — and says that the live
figure is the web-platform-tests row of `README.md`, which `tools/ci/check_numbers.py --write`
refreshes from the ledger. That pull request takes no phase and no finding: it moves no
scoreboard, and the only scoreboard figure it quotes is the ledger's own row, already
refreshed by the re-vendor. Nothing else in the document was touched — the jsdom corpus count
(678, which `check_numbers.py` confirms), what Phases 36, 37, 42 and 47 added, the "still
missing" list, and the sentence that the rest of web-platform-tests has not been run, which is
still true of a suite of 507 files.

## Files

`tests/wpt/README.md`, `tests/wpt/MANIFEST.txt`, `tests/wpt/expected-failures.txt`,
`docs/phases/1492-the-pin-moved-to-the-present-upstream-commit.md`,
`docs/findings/1492-the-pin-moved-to-the-present-upstream-commit.md`.
