# The pin moved to the present upstream commit

`tests/wpt/MANIFEST.txt` had pinned `f2b7b7add0` (14 November 2026) since Phase
1328 vendored the encoding script tests, and nothing had moved it since: the two
files Phase 1357 took ahead of it were the only exceptions, and they were recorded
as `# later:` lines beside it. Phase 1492 re-vendors the whole copy to
`4ad746aa56904f76f7ae069c404c66de1e30564d` (27 December 2026) — the first time the
pin moved — because the rule that reads that date was about to stop every pull
request in the repository.

## Why now, and not when a test failed

`tools/conformance/run_wpt.py`'s `say_pin()` fails a run when the pinned copy is
older than `WPT_PIN_AGE` (60 days, `Makefile:171`), and it fails on the **age
alone**: it does not ask whether any file moved. `make wpt` is a job of every pull
request (`.github/workflows/ci.yml:843`). At the copy of 14 November the age was 43
days on 27 December, so on 14 January 2027 every open and every incoming pull
request would have failed a job for a reason no agent caused — including the
landing session's lot, and the pull requests 45 to 200 commits behind `main` that
were already waiting. `tests/wpt/README.md` says a re-vendor is the event that
restarts that clock, so the re-vendor was worth doing for the clock even before its
tests were worth doing for what they ask.

## What moved upstream, and how it was proved

Of the 618 files the manifest lists, **twenty-one** differ from the copy of 14 November; none
disappeared. The work was derived twice, because `main` moved underneath it: on the
copy of 366 files the first pass found ten, and after Phase 1440's `dom/events` family
and `resources/testdriver.js` joined the manifest — 574 files — a second pass over all
40 directories found four more, three of them in `dom/events/` and one the testdriver
itself, which Phase 1440 had taken at the old pin. The list came from `git/trees/<commit>:<dir>` for each of the 34 directories the
manifest names, comparing the blob id upstream has at each commit with the id
`MANIFEST.txt` records — no file was rewritten on the strength of a diff. Each of
the ten was then fetched at `4ad746aa5690` and its bytes hashed to the id the tree
listing had said, the way `tools/reftests/pin.py` defines an unmodified file:
`sha1("blob <len>\0" + bytes)`.

| File | Why upstream moved |
| :--- | :--- |
| `css/css-flexbox/parsing/flex-{computed,invalid,valid}.html` | "[Test cleanup] Port CSS parsing tests to WPT" |
| `css/css-grid/parsing/WEB_FEATURES.yml` | the same GFC work, metadata only |
| `css/css-grid/parsing/grid-content-sized-columns-resolution.html` | "[GFC][Integration] Allow content-alignment values that keep the tracks at the start", 7 December |
| `dom/nodes/Document-createProcessingInstruction.js` | "Test the XML Name and Char productions for PI attributes", 16 November |
| `dom/nodes/Document-importNode.html` | "document.importNode() should accept DocumentType nodes", 15 November |
| `dom/nodes/Node-normalize.html` | "Test the observable effects of normalize()", 12 December |
| `encoding/streams/encode-utf8.any.js` | "TextEncoderStream converts one code unit at a time" (2 December) and "Use NewDecoderWithoutBOMHandling in TextEncoderStream" (9 December) |
| `streams/readable-streams/general.any.js` | "Don't defer promise resolution via SafeResolve on the basis of a callable-then property", 26 November |

`Node-normalize.html` gained `<script src="mutationobservers.js">`. The runner
inlines a test's external scripts, and that file was not vendored, so all three of
the new subtests failed with `checkRecords is not defined` before any behaviour was
measured. It is vendored too, at the same commit, with its blob id verified the same way; two of the three then passed. A failure caused by a
prerequisite that was not taken is not a defect of the engine, and listing it as
one would have hidden the defect that remains.

## Measured, before and after

| | before (the copy of 14 November) | after (the copy of 27 December) |
| :--- | :--- | :--- |
| subtests passing | 19,030 | **19,612** |
| subtests in the run | 20,137 | **20,800** |
| files | 507 | 507 |
| listed failures | 1,107 | **1,188** |
| failures not listed | 0 | 0 |
| the copy's age | 44 days | **0 days** |

`WPT_FLOOR` goes 19,030 → 19,612, which is 582 more passing subtests on 663 more asked. `expected-failures.txt`
lost six rows and gained fifteen; the six are the grid rows whose subtest *names*
carry the expected value, which the 7 December change reworded, and the fifteen are
the eight new `flex-invalid.html` cases, the six renamed grid cases, and the one
`normalize()` case that still fails with its support file present. Finding 1492 has
each with what the engine said instead.

**Both sides were run on one engine, and the numbers were taken again after each lot.** The figures this pull request first reported (12,211, then 12,216) were measured against a `main` that has since moved three times. `main` now holds the `url/` family and 618 manifest files, so the pin moved with it: the copy is at upstream `9af3c02fff5c` (28 December 2026) and every file in it is the blob that commit has. On the merged tree this branch gives **19,612 / 20,800 in 507 files, 1,188 listed, 0 not listed**, and `origin/main` alone, run against the same binary because this pull request changes no `src/` file, gives **19,030 / 20,137 with 1,107 listed**. The difference is the five `url/` files taken at the new pin: `url/resources/urltestdata.json` alone grew by 112 cases, and the family it feeds asks 663 more subtests, of which 582 pass. Eighty-seven rows were written and six pruned.

The two `# later:` lines are gone, and not because they were forgotten: the new pin
*is* a descendant of `f0045110fe` and holds both files byte-identically, so they are
simply at the pin now. Keeping the lines would have made the manifest claim an
exception that no longer exists, which is the thing `verify_copy()` cannot see.

The clock runs to 25 February 2027. `docs/tasks/1492-what-the-newer-tests-reveal.md`
carries what the fifteen new rows say about the engine.
