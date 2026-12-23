# A vendored copy of the tests can be older than the standard without saying so

**A vendored copy of the tests can be older than the standard without saying so.** `tests/wpt/MANIFEST.txt` holds the Git blob id of every file as the pinned commit has it, and `tools/conformance/run_wpt.py` fails a run when one of them differs. That is a check on *editing*, and it says nothing about *age*: a directory that is exactly the copy of a commit seven days old passes every run, however far the standard has moved since. Phase 1357 found the cost of that — the encoding script tests of `f2b7b7a` (13 November 2026) were five days older than the Encoding Standard's *Reset TextDecoder when decode() throws* (`7d2e3e08e1`, 18 November) and seven days older than the web-platform-tests change that rewrote their expectations (`f0045110fe`, 20 November). Two rows of `expected-failures.txt` and half of Phase 1337's ISO-2022-JP work had been measured against the older rule, and the row Phase 1357 set out to fix (`euc-jp-restore`) was not a defect at all.

**Still open:** nothing in `make wpt` says how far the pin is from upstream's tree. What a check wants: the pin's commit and date already in `MANIFEST.txt`'s first line, so a run can say how old the copy is and refuse one older than a stated age (a number the person sets, as `XML_FLOOR` and the ASan floors are), or compare the copy with `web-platform-tests/wpt`'s tree when it has the network and report the files that changed, as `--show` reports failures. A refusal is the smaller change and needs no network; a report names what to re-vendor. Wherever the number lands, "how to take a newer copy" in `tests/wpt/README.md` should then also say when to look, which today is only a paragraph of judgement ("When to re-vendor") with one worked example, Phase 1357's.

## Files

`tools/conformance/run_wpt.py`, `tests/wpt/MANIFEST.txt`, `tests/wpt/README.md`, `Makefile` (if a floor or an age lives there)

## Described in

`tests/wpt/README.md` ("When to re-vendor", and the pin paragraph that names the two files later than it), [`docs/phases/1357-the-standard-moved-under-the-vendored-tests.md`](../phases/1357-the-standard-moved-under-the-vendored-tests.md), [`docs/findings/1357-the-standard-moved-under-the-vendored-tests.md`](../findings/1357-the-standard-moved-under-the-vendored-tests.md)

## Note

The manifest's own rule — "Do not edit a test" — is what makes the age invisible: the copy is right, and being right about the wrong text is what a stale copy is. Phase 1357 re-vendored two files out of 268; the other 266 are still the copy of 13 November 2026, and nothing says whether any of them has moved.
