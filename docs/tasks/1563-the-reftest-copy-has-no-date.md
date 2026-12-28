# The reftest copy (tests/wpt-reftests) has no date, so no run says how old it is

**The second vendored copy has the gap Phase 1357 named and #1390 mended for
the first.** `tests/wpt/MANIFEST.txt`'s head carries `# pin: <sha> <date>`,
every `make wpt` prints the copy's age, and the run fails past `WPT_PIN_AGE`
(60 days, in the Makefile). `tests/wpt-reftests/MANIFEST.txt` writes the
commit where a date could be — `# web-platform-tests/wpt at <sha> (<sha>):`,
its own ref written back by `tools/reftests/vendor.py` — so
`tools/reftests/run_reftests.py` can prove the tree unedited but cannot say
whether it is current. The pin `d4717eda0cb8` is upstream's commit of
2026-12-03 (its committer date), and nothing in this repository says so: a
copy of the reftests taken weeks before a CSS Color or Backgrounds change
would be graded, green, against the older text.

**Still open:** the date, and saying it. `tools/reftests/vendor.py` writes
`# pin: <sha> <date>`, the date read from the committer date in the API answer
it already fetches to resolve the ref; `tools/reftests/pin.py` — the one file
both reftest tools already read the manifest through — reads the head's pin
(and any `# later:` line, though a whole-corpus vendor writes none) and works
out the age; `run_reftests.py` prints that age every run and fails past
`--max-pin-age`, which `make reftests` passes from `REFTTESTS_PIN_AGE`
(60 days, as `WPT_PIN_AGE`). `MANIFEST.txt`'s head is rewritten in the new
form at the same pin, and `tests/wpt-reftests/README.md` gains the age
section `tests/wpt/README.md` has. Nothing re-vendors on a clock: past the
limit the run asks someone to look, and moving `REFTTESTS_PIN_AGE` is the
person's, as `WPT_PIN_AGE` is.

## Files

`Makefile` (`REFTTESTS_PIN_AGE`, the `reftests` target),
`tools/reftests/pin.py` (the head's pin, its age, the saying),
`tools/reftests/run_reftests.py` (prints it, `--max-pin-age`, the controls),
`tools/reftests/vendor.py` (writes the date), `tests/wpt-reftests/MANIFEST.txt`
(the head, at the same pin), `tests/wpt-reftests/README.md` (what an age means)

## Described in

[`docs/tasks/1357-a-vendored-copy-of-the-tests-can-be-older-than-the-standard.md`](1357-a-vendored-copy-of-the-tests-can-be-older-than-the-standard.md),
still-open paragraph; #1390 (the same mend for the wpt copy, no phase);
[`tests/wpt/README.md`](../../tests/wpt/README.md), "How old the copy is, and
why a run says so"; Phase 1357, finding 1357

## Note

Claimed in #1563 (Bracken, 28 December 2026). No engine file changes: the
runner's verdicts, the ledger and every pair's grading are untouched, so the
only way this can break `make reftests` is by saying the copy is old, which
is the point. `tools/conformance/run_wpt.py` keeps its own `read_pin` for the
wpt copy, as it had; this adds the shared reading to `pin.py`, where both
reftest tools already meet.
