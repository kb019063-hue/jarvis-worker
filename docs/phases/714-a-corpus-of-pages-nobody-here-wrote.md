# Phase 714 — A corpus of pages nobody here wrote, graded by agreement

**Finding:** [`docs/findings/714-the-engine-disagreed-with-itself-on-199-pairs.md`](../findings/714-the-engine-disagreed-with-itself-on-199-pairs.md)
**Task:** `ROADMAP.md` Wave 7 row 38's other half, and row 1 of `tools/tasks.py`:
pixels. Phase 704 ([`docs/phases/704-a-layout-diff-against-the-reference-engine.md`](704-a-layout-diff-against-the-reference-engine.md))
laid the same page out twice, in this engine and in Chromium; this one renders
the same page twice, in this engine and in itself, over pages chosen by
someone with no opinion about Litebird.
**Open rows it leaves:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)

## What landed

| file | |
| :--- | :--- |
| `tools/reftests/vendor.py` | reads two directories of `web-platform-tests/wpt` at one commit, follows every `href` and `src` a copied page points at, and writes the corpus with a `MANIFEST.txt` of Git blob ids |
| `tools/reftests/pin.py` | the one gate that decides whether a file here is the file upstream has: `vendor.py` writes the manifest through it, `run_reftests.py` refuses through it |
| `tools/reftests/run_reftests.py` | discovers each pair from the page's own `<link rel="match">` / `rel="mismatch">`, paints both halves, compares the decoded pixels, enforces the ledger, and can `--explain` one pair |
| `tests/wpt-reftests/` | 856 vendored files (3.7 MB), `MANIFEST.txt`, `ledger.txt`, `README.md` |
| `Makefile` | `reftests`, `reftests-write` |
| `.github/workflows/ci.yml` | the `wpt-reftests` job: the six controls, then the corpus |

The PNG is read back by `tools/conformance/render_check.py`'s decoder, imported
rather than copied: the engine is never asked to grade its own writer, and the
one independent reader in the repository now guards both render oracles.

```
$ make reftests
Self-test (fabricated pairs, right answers known by construction):
  same page against itself passes          ok
  a one-step difference fails              ok
  a difference passes a mismatch pair      ok
  an identical pair fails a mismatch pair  ok
  a second reference is graded too         ok
  a missing reference is not a pass        ok
  6/6 controls pass

Reftests — tests/wpt-reftests, pinned to d4717eda0cb8
  502 pairs from 808 pages rendered once each: 303 agree, 199 disagree, 0 could not be graded
  343 pages state no pair (not reftests, or their reference is elsewhere)
  11 agreeing pair(s) are two flat canvases, which an engine that paints nothing would also pass; every mismatch pair is the control on that
  discrimination: 100/120 couples of pages that are not partners still paint differently
  ledger: 199 pair(s) recorded, and exactly those this run
```

44 seconds at `-j4`, no network, no npm install, no font to have in common.

## Why an oracle with no expectations, when two render witnesses exist

`make render-conformance` compares a PNG with an assertion written in this
repository, and `make reference-diff` compares a layout with another engine's.
Neither can find a bug in a page nobody here thought to describe: the first
grades a guess, and the second asks a question about boxes. A reftest is two
pages and one sentence — *these must paint the same pixels* — so there is
nothing to guess wrong in the same way twice, and the sentence was written by
the people who wrote the CSS. The four failures this phase can name
([finding](../findings/714-the-engine-disagreed-with-itself-on-199-pairs.md))
are all in pages no fixture in `tests/render` resembles.

## What the vendoring had to learn

**A reftest is paired by its `match` link, not by its file name.** The first
idea was the convention `foo.html` / `foo-ref.html`, which is what the W3C
docs describe; measured on `css/css-borders`, 41 of 273 markup files have a
name-sibling partner. The links say more: 219 of 327 in `css/css-backgrounds`
declare a partner, and some point at a *shared* page two directories up
(`reference/background-334-ref.xht`) or at another test's reference
(`background-origin-003.html` matches `background-origin-002-ref.html`). The
harness therefore reads the `<link>` and knows nothing about names. There is no
`css/css-color/reftests/` either — the idea that areas keep their reftests in a
subdirectory is a `css-grid`-ism; the tests sit at the top level and their
references are one down.

**The closure is walked from the tests, so nothing copied here is unused.** A
`reference/` directory copied whole would drag in files no test points at, and
"vendored but not run" is the state in which a fixture rots.

**A pinned corpus must be refused, not warned about, in both directions.**
`MANIFEST.txt` lists a blob id per file; a page whose bytes changed fails, and
so does a page that is here without being listed. The second half matters as
much as the first — adding a page of one's own to a directory whose whole point
is that nobody here wrote it is how an oracle like this quietly becomes
`tests/render`. `pin.py` holds the rule once, so `vendor.py --check` and the CI
gate cannot drift apart, and it needs no network: the sha is read from the
manifest header it pins.

**A harness whose failures depend on which thread wins is worse than no
harness.** The first full run reported one page as "the PNG does not read:
truncated `IDAT` chunk", and the file on disk was a well-formed 1.9 MB PNG. Two
threads had reached the same shared reference at the same moment, both missed
the cache, and each wrote the same path: the loser read a half-written file and
*cached the error*. `Renderer` now takes a lock per page and hands the same
decoded image to whoever asks, and a page is painted exactly once whatever the
`--jobs` count. Proof rather than reasoning: the run is repeated at `--jobs 2`
and `--jobs 4` and its ledger compared — same 199 lines, both times, in both
orders.

**The corpus is sensitive, and the ledger is what says so.** One line added to
`hsl_to_srgb` — `s_pct *= 0.5;`, half as colourful as asked — leaves every pair
whose two halves both spell the colour with `hsl()` agreeing with itself, as any
differential must, and reddens the 42 pairs where a test says
`hsl(120, 75%, 50%)` and its reference paints `#008000`: the run goes from
`303 agree, 199 disagree` to `261 agree, 241 disagree`, exits 1, and prints
`REGRESSION css-color/hsl-001.html -> css-color/greensquare-ref.html` for each of
them. Reverting and rebuilding returns to `ledger: 199 pair(s) recorded, and
exactly those this run`. That the mutation is *partly* invisible is the limit of
the lane, stated rather than glossed: a change that treats both halves alike
cannot be seen by a check that they agree, which is why this row sits next to
`make reference-diff` and not instead of it — one oracle is differential, the
other absolute, and neither is a substitute for the other.

**The engine's PNG writer stops compressing at some point, and the harness must
not lean on it.** An 800×600 canvas comes out as one `IDAT` of stored deflate
blocks, 1,920,756 bytes for a page that is mostly white — `src/net/Deflate.cpp`
keeps the stored form when it is smaller than the Huffman one, and here the
Huffman pass does not win. Eight hundred of those is 1.5 GB in a temporary
directory, so `--render-png` output is deleted as soon as it is decoded and the
pixels are what the cache holds. (Worth its own look: a writer that cannot beat
"store" on a page of white is a writer whose cost is fixed at 1.9 MB per paint,
which is 40× what the run needs.)

## What this cannot see, said plainly

Agreement is not correctness: an engine that paints one flat picture passes
every pair whose two pages it renders alike, which is most of the pairs whose
difference is a feature it does not have. Three things answer that, and none is
a pretence of completeness: the corpus is kept in *pairs of the same
construct*, so a `match` that goes green because both halves were ignored
instead of being honoured is caught by `background-clip` and friends disagreeing
with their reference's *explicit* geometry; every `mismatch` pair in the tree
(4 of them here, which is too few and is an open row) fails if the two pages
agree; and `discrimination` samples 120 couples of pages that are not partners
and requires that they paint apart — 100 of 120 do, and 20 of 120 being flat
green squares against flat green squares is what a corpus of `reference/` pages
looks like, which is a measurement of the corpus as much as of the engine. The
11 agreeing pairs that are two flat canvases are counted and named in the
report rather than left out of it.

