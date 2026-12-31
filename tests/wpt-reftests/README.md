# Reftests from web-platform-tests, vendored and pinned

```
web-platform-tests/wpt at d4717eda0cb87a9e36c0e15b11f0f43f266321f3 (read from MANIFEST.txt)
css/css-color            318 pairs    480 files
css/css-backgrounds      219 pairs    376 files
```

Two directories of the suite browsers are tested with — 856 files, of which
537 pages declare a partner, giving 502 pairs that can be graded here — kept as
the pages upstream publishes them, for one reason: a reftest states no
expectation. It
pairs a page with a reference and says *these must paint the same pixels*
(`<link rel="match" href="…">`), or *these must not* (`rel="mismatch"`). Every
other render witness in this repository compares a rendering with something this
repository wrote down — `tools/conformance/render_check.py` reads
`tests/render/reftests.json`, whose assertions were written here — so none of
them can find a bug in a page nobody here thought to describe. Here the check is
two renderings of the same engine against each other, and both pages came from
somewhere else.

Neither half asks for another browser, a network at run time, or a font: the
same binary paints both pages, so whatever this engine does with a font it does
to both sides of the pair. That is the property that makes the oracle cheap
enough to run on every pull request, and the property that limits it, which is
written down below.

## What is here, and what is not

`tools/reftests/vendor.py` copies the top level of each set — the files whose
names begin with the test's — plus whatever a copied page points at, following
`href` and `src` through `reference/`, `support/` and `resources/`. What is
deliberately not here:

- `parsing/`, which is a testharness suite: a JavaScript runner grades it, and
  this engine does not have that runner. Those tests are graded by
  `tools/conformance/run_css_parsing.py` instead.
- `crashtests/`, which must not crash rather than must match, and is a different
  question with a different harness.
- `animations/`, whose pairs differ over time. Both halves would be rendered at
  one instant, which is a thing this engine does not model yet.
- `hidpi/`, which is measured in device pixels of a scale factor the renderer
  does not have.
- any pair that needs a downloaded font. `fonts/Ahem.ttf` is inline in the pages
  that use it and needs no download; the pages that fetch a font from `//` are
  left out by the same rule that leaves out any url. A test whose whole point is
  glyph rasterisation cannot be graded by agreement between two pages that get
  the same glyphs.

## The corpus may not be edited

`MANIFEST.txt` lists the Git blob id of every file here, as the upstream commit
has it. `tools/reftests/run_reftests.py` hashes each page it is about to render
against that list before it renders anything, and stops on a disagreement — in
either direction: a file whose bytes changed, and a file that is here without
being listed. The second matters as much as the first: a page added by hand is
an expectation in disguise, which is the thing this directory exists to be free
of. A fixture may be re-vendored on purpose (`python3 tools/reftests/vendor.py`)
and the pin moves with the commit it names; it may not be tuned until it passes.

This is the rule `tools/ci/check_pr.py` checks by refusing a pull request whose
numbers or files collide with another's, and it is why the manifest is committed
rather than fetched: the run needs no token and no network.

**How old the copy is, and why a run says so.** `MANIFEST.txt`'s head is
read, not just its listing: `# <repo> at <sha>:` is the commit and
`# pin: <sha> <date>` is the day that commit is (2026-12-03 here, upstream's
committer date), and a `# later: <path> <sha> <date>` line would be a file
taken at a newer commit (none here: `tools/reftests/vendor.py` takes the
whole corpus at one ref, and writes the pin line from the answer it already
fetches). Every run of `tools/reftests/run_reftests.py` prints the age of
the copy, and `make reftests` fails when it is older than
`REFTTESTS_PIN_AGE` in the Makefile — 60 days today — because a copy can be
exactly the one `MANIFEST.txt` describes and still be too old to measure
against: Phase 1357 found the wpt copy a week older than the Encoding
Standard it was measured against while every run passed, and this copy had
no date at all for a run to read, its head writing the commit where a date
could be. Being unchanged is not being current, and the manifest check
cannot see the difference.

**When to re-vendor.** Re-run `python3 tools/reftests/vendor.py`, which
writes the new commit and its date on the `# pin:` line, then
`make reftests-write` in the same change: the ledger is a statement about
this tree, and the runner refuses a ledger written against a different
commit than the pin. A re-vendor is also when the clock starts again.
Editing a vendored file instead would put this repository's word against
its own manifest rule — the thing this directory exists to be free of.

## `ledger.txt`: the debt, as a list of pairs

`ledger.txt` names every pair this engine paints apart — `test -> reference`,
one per line, sorted — and the run compares the list with what it finds. That
is the whole gate, and it is stricter than a count in the one way that matters:
a change that fixes one pair and breaks another keeps the number and changes the
list, and the list is what is checked.

- A pair newly red that the ledger does not record fails the run. It is a
  regression until it is understood, and "understood" here means a finding in
  `docs/findings/` and a line added by `make reftests-write` in the same pull
  request, with the reason in the pull request.
- A recorded pair that has started passing fails the run too, with `FIXED` on
  it. A debt that is paid is deleted the day it is paid, or the next run cannot
  tell the payment from a flake — which is the same rule
  `tests/reference/ledger.json` runs under.
- The ledger is compared on a whole run of the whole corpus only. `--set` and
  `--limit` are for looking at something, and a look at a third of the corpus
  would report two thirds of the debt as paid.

There is no reason word per line on purpose. A reason is a claim about *why* two
pages differ, and 199 of them written by the tool that found them would be 199
fabrications: what the harness knows is which pairs part, and
`--explain <test>` prints the pixel and the declaration where a given pair
parts. What a pair means goes into a finding, where it can be argued with.

## Running it

```
make reftests                                          # what CI runs
make reftests-write                                    # refresh the ledger from a run
python3 tools/reftests/run_reftests.py --self-test      # the controls (pairs and pin age)
python3 tools/reftests/run_reftests.py --set css-color --limit 20 --verbose
python3 tools/reftests/run_reftests.py --explain css-backgrounds/box-shadow-005.html
python3 tools/reftests/vendor.py --check               # the pin, on its own
```

## What this cannot see

Agreement is not correctness. An engine that painted nothing would pass every
pair whose two pages it renders identically — including every pair that differs
only in a construct it does not implement — so the passing pairs are counted and
the flat ones are named in the report, and the `mismatch` pairs are run as
controls on exactly that failure. A pair that goes red means one of two things:
the engine disagrees with itself about a CSS construct, or it disagrees with
what the construct means. The first is always a bug and the second usually is;
which one it is takes a reading of the page, which is what the finding for each
one is for.
