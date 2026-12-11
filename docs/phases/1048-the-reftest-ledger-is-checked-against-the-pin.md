# Phase 1048 — The reftest ledger is checked against the pin

- **Finding:** [1048 — A reftest re-vendor could leave the ledger and the pin disagreeing](../findings/1048-the-reftest-ledger-was-written-against-another-commit.md)
- **Task:** [The vendored reftest pairs are triaged by hand](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md) (row 2)
- **Pull request:** `#1048`
- **Date:** 2026-12-10

## What changed

`tests/wpt-reftests/MANIFEST.txt` records the upstream commit the vendored corpus is pinned to (`# web-platform-tests/wpt at <sha>`), and `tests/wpt-reftests/ledger.txt` records the commit *it* was written against (`# against web-platform-tests at <sha12>, <n> pairs graded.`). When a re-vendor changes the pin in `MANIFEST.txt`, nothing asked whether the ledger was re-written to match. A run would then grade pairs from one corpus against a ledger that described another, and the ledger — the debt the run is graded against — would be silently wrong.

`tools/reftests/run_reftests.py` now reads the ledger's recorded commit (`ledger_pin`) and compares it to the manifest's pin (`sha[:12]`, the same twelve characters `write_ledger` writes) through `ledger_pin_mismatch`, immediately after `pin.check` passes and before any page is painted. A disagreement exits 2 — the same code the pin check itself uses for "the corpus on disk is not the corpus that was vendored" — with a message saying what the two commits are and that a re-vendor must come with a re-write (`make reftests-write`) in the same change.

The check knows which run it is guarding. The explicit whole-corpus `--write` is the *repair* path — its whole purpose is to rewrite the ledger to match a re-vendored manifest — so it is allowed through the gate. A gate that refused `--write` would strand a valid re-vendor with a stale ledger in a catch-22: it would tell you to run `make reftests-write` and then block that same command before `write_ledger` could do anything. A normal graded run still stops on a mismatch.

## Oracle

`tools/reftests/run_reftests.py --self-test` gains two controls: one that the ledger's pin is read at all, and one that a ledger pin which disagrees with the manifest's is caught as a mismatch. Both run in CI as part of the `wpt-reftests` job, which already runs `--self-test` before `make reftests`. The existing corpus agrees with itself (both files record `d4717eda0cb8`), so the check is transparent on a clean tree and red only when the two are told apart.

## Verification

- `python3 tools/reftests/run_reftests.py --binary build/litebird --self-test` — 10/10 controls pass (the six pre-existing plus four that exercise the gate: the ledger's pin is read, a disagreeing pin refuses a graded run, a matching pin does not refuse, and the `--write` repair path is not refused).
- Reproducing the repair scenario on a synthetic two-file corpus with a stale ledger header: the `--write` run exits 0 and rewrites the header to the manifest's pin; a graded run of the same corpus exits 2 and prints the mismatch.
- `make reftests` — runs clean; the pin check does not fire because the ledger and the manifest agree.
- No engine source file is touched; the change is in the reftest harness alone.
