# Eleven rows of "Open tasks" are done, and the table still says open

**Eleven rows of "Open tasks" are done, and the table still says open**, found
on 28 December 2026 on `fe1c678` by an agent that spent its first hour on four
of them before finding one that was not finished.

`python3 tools/tasks.py` is the only list an agent has to choose from, and it
said 137 open of 151. Eleven of those have nothing left in them:

| row | nothing is left of it because | how it was checked |
| :--- | :--- | :--- |
| 57 `Date`'s GMT and UTC names | Phase 566 | the row's Note: closed for alias identity; the rest are other rows |
| 90 a layered `background`, a `border-image` shorthand | Phases 963 and 1522 | its own file says so on both halves |
| 113 `inline-flex`/`inline-grid` sizing | Phases 848 and 1276 | `<span style="display:inline-flex"><span>x</span></span>` in a 500px block is `6.02x12`, not 500 |
| 116 a float inside an inline box | Phase 1292's family | the float has its `20x50` rectangle and the text beside it moves |
| 117 the widest word | Phase 1164 | `longest_word_width` measures with `FontRenderer`; no 0.55em estimate is left |
| 118 an inline generated box collapses `pre` text | Phase 1217 | "Still open: nothing of this row's question" |
| 120 a grid container's raw text at `line-height` | Phases 1135 and 1276 | `<div style="display:grid"><span style="line-height:40px">x</span></div>` is `800x40`, `display: block`, `offsetWidth` 800 (Chromium 158: 40) |
| 121 an inline box's rectangle | Phases 1212, 1253 and 1422 | its own two probes agree with Chromium; the short-line clause is Phase 1402's row |
| 149 a private name minted in another realm | Phase 1490 | one process-wide serial; the ten realm cases pass |
| 150 a field named `get`/`set` before a generator | Phase 1510 | the lookahead; the two grammar cases pass |
| 46 service workers, step 5 | Phase 1497 | `clients.matchAll`, `clients.get`, `clients.claim` and `postMessage` are defined in `ServiceWorker.cpp` |

Rows 118 and 121 say in their own files that their strike "waits for room" in
`AGENTS.md`. There is room: 77,281 of 80,000 bytes.

**The strikes landed under #1594** (29 December 2026), with each row checked
again on `main` `786f5e2` before it was struck: Date's GMT/UTC identity and
shared mutation, the `border-image` computed read-back and the layered
`background` (the `border-image: inherit` door Phase 1522 left in the row now
answers the parent's composed value, as Chromium 158 does — probed through
`tools/watch/chrome.sh`), the `inline-flex`/`inline-grid` width and the grid
raw text (the `span` in the grid has Phase 1276's rectangle and answers `40px`
where the file recorded `12.5px`), the pre run, the inline rectangle
(`line-height: 8px` reports `8.00x…`, and the short-line clause is the strut
row's), the private-name serial and the `get`/`set` grammar shapes. **Eight of
the eleven are struck. Three are not, because the audit's table was wrong
about them:**

- **service workers, step 5** — the audit named Phase 1497, which is a
  gradient phase, and half of what it cited is not there: `clients.claim`,
  `clients.matchAll` and `clients.get` are in `ServiceWorker.cpp`, but
  `postMessage` both ways is not (the task file still lists step 5 open). The
  row stays.
- **a float inside an inline box** — Phase 1196's headline holds (the float is
  laid out and the text stands beside it), but the row's own file lists
  remainders of its own question (the shrink-to-fit box too wide, the float as
  a direct child counted in its width, four hosts where Chromium stands the
  float elsewhere) and says the row stays open until it has room. It has room
  now and still no strike: the remainders are real, and they are the row's.
- **the widest word** — the estimate is gone since Phase 1164, but the file's
  remainder ("the minimum is not a full line-breaking implementation:
  Unicode opportunities, grapheme clusters, nowrap/pre whitespace, style
  boundaries and spacing") names no other row to hold it, so striking the row
  would orphan it. It stays until that remainder has a row of its own or
  lands.

The audit's row numbers were the table of 28 December 2026; the table
renumbered since, and the rows above are found by title.

**Still open:**

1. **Three of the eleven** (above): the rows that the audit counted done and
   are not. Each needs its own piece of work, not a strike.
2. **The reason there were eleven** is mended: the document-only strike rule
   is on `main` (`AGENTS.md`, "The files every pull request changes", point 4;
   `docs/rules/files.md`; `check_pr.py`'s `struck_only`), and #1594 is its
   first user.
3. **Whatever else the eleven hold** — none was found: the eight struck rows
   were checked against their whole files, and the three that stay open are
   said above in so many words.

## Files

`AGENTS.md` (the rule in "The files every pull request changes", point 4, and
this row), `tools/ci/check_pr.py` (`struck_only`, `landed_phases`, the case in
`rows_of_others`, and four self-test cases), `docs/rules/files.md` (why).

## Described in

`AGENTS.md` → "The files every pull request changes", points 4 and 5; #1562
(closed, empty, with this audit as its comment); #609, 30 November 2026, which
is why a row is not rewritten by a number replaced through the whole file.

## Note

Check a row against the engine before claiming it: `build/litebird
--run-script <js> <page>` answers `getBoundingClientRect` in a page of one's
own, and `python3 tools/tasks.py N` prints the row's whole file, where the
clause that closed and the phase that closed it are usually named already.
