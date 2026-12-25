# A vendored copy of the tests can be older than the standard without saying so

**A vendored copy of the tests can be older than the standard without saying so.** `tests/wpt/MANIFEST.txt` holds the Git blob id of every file as the pinned commit has it, and `tools/conformance/run_wpt.py` fails a run when one of them differs. That is a check on *editing*, and it says nothing about *age*: a directory that is exactly the copy of a commit seven days old passes every run, however far the standard has moved since. Phase 1357 found the cost of that — the encoding script tests of `f2b7b7a` (13 November 2026) were five days older than the Encoding Standard's *Reset TextDecoder when decode() throws* (`7d2e3e08e1`, 18 November) and seven days older than the web-platform-tests change that rewrote their expectations (`f0045110fe`, 20 November). Two rows of `expected-failures.txt` and half of Phase 1337's ISO-2022-JP work had been measured against the older rule, and the row Phase 1357 set out to fix (`euc-jp-restore`) was not a defect at all.

**Done in #1390**, no phase and no finding: a check in the runner and a document, no engine file. `MANIFEST.txt`'s head now carries the pin's date (`# pin: <sha> <date>`, beside the `# <repo> at <sha>:` line `tools/reftests/pin.py` already reads for the reftest copy) and a `# later: <path> <sha> <date>` line for each file taken at a newer commit. `run_wpt.py` reads that head: every run prints `the pinned copy: web-platform-tests/wpt at f2b7b7a (2026-11-14), 39 days old; 2 file(s) later than the pin`, and `--max-pin-age DAYS` fails the run past a limit, which `make wpt` passes from `WPT_PIN_AGE ?= 60` in the Makefile — a number the person moves, as `XML_FLOOR` and the ASan floors are. A run with no `# pin:` line in the manifest reports no age rather than guessing, and `--self-test` checks the parsing, the wording and the arithmetic on fixed dates.

**Still open:** the second vendored copy, `tests/wpt-reftests`, has the same gap and not even a date — its `MANIFEST.txt` writes the commit where a date could be (`# web-platform-tests/wpt at <sha> (<sha>):`), and `tools/reftests/vendor.py` would have to write one for `run_reftests.py` to read. The `WPT_PIN_AGE` floor is a number to keep moving: nothing re-vendors a corpus on a clock, so a run past the limit asks someone to look, and the person may find 60 days too long or too short once it has fired once.

## Files

`tools/conformance/run_wpt.py`, `tests/wpt/MANIFEST.txt`, `tests/wpt/README.md`, `Makefile`

## Described in

`tests/wpt/README.md` ("How old the copy is, and why a run says so", and "When to re-vendor"), [`docs/phases/1357-the-standard-moved-under-the-vendored-tests.md`](../phases/1357-the-standard-moved-under-the-vendored-tests.md), [`docs/findings/1357-the-standard-moved-under-the-vendored-tests.md`](../findings/1357-the-standard-moved-under-the-vendored-tests.md)

## Note

The manifest's own rule — "Do not edit a test" — is what made the age invisible: the copy was right, and being right about the wrong text is what a stale copy is. The reftest copy is the one to watch next: it is the corpus `make reftests` grades by pixel agreement, and nothing there has a date at all.
