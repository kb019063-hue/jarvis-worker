# Finding 1048 — A reftest re-vendor could leave the ledger and the pin disagreeing

- **Phase:** [1048 — The reftest ledger is checked against the pin](../phases/1048-the-reftest-ledger-is-checked-against-the-pin.md)
- **Task:** [The vendored reftest pairs are triaged by hand](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)
- **Date:** 2026-12-10

## Root cause

The reftest harness keeps two records of the upstream commit the corpus comes from. `tests/wpt-reftests/MANIFEST.txt` carries the full SHA in its first comment line, and `tests/wpt-reftests/ledger.txt` carries the first twelve characters of it in its own header, written by `write_ledger` when the ledger is refreshed. `pin.check` reads the manifest and verifies every vendored file hashes to the blob id that commit has — but it never looked at the ledger, and nothing else did either.

A re-vendor (`tools/reftests/vendor.py`) rewrites `MANIFEST.txt` with the new commit. The ledger is only re-written by `make reftests-write`, a separate command. The row's own text says "a re-vendor must come with a re-write in the same pull request" — but that was a convention, not a check. Nothing in the harness asked whether the two records still agreed. A run that followed a re-vendor without a re-write would grade pairs from the new corpus against a ledger describing the old one, and the ledger — the list of pairs the engine is known to paint apart — would be silently wrong: pairs that had healed would still be recorded as failing (masking a fix), and pairs that had newly come apart would not be recorded (masking a regression).

## The fix

`run_reftests.py` gains a `ledger_pin` function that reads the twelve-character commit from the ledger's header, and a `ledger_pin_mismatch` gate that compares it to the manifest's `sha[:12]`. The main flow applies the gate immediately after `pin.check` passes. A disagreement exits 2 with a message naming both commits, the same exit code the pin check uses for a tree that disagrees with its manifest.

The gate distinguishes a graded run from the `--write` repair path. `ledger_pin_mismatch(recorded, sha, write=True)` always returns False: the explicit whole-corpus rewrite exists *to* repair a stale ledger against a new pin, and refusing it would create a catch-22 where the gate tells you to run `make reftests-write` and then blocks that same command before `write_ledger` can run. Only a normal graded run (write=False) stops on a mismatch.

## Bite proof

The `--self-test` writes a fabricated `MANIFEST.txt` pinned to one commit and a `ledger.txt` written against another, and its controls assert that `ledger_pin` reads the ledger's commit, that `ledger_pin_mismatch` refuses the graded run on the disagreement, that a matching pin is not refused, and that the `--write` repair path is allowed through. On the pre-phase code there is no gate and no `--write` interaction, so those controls cannot even be written. On the post-phase code, a re-vendor that forgets the re-write makes a graded run exit 2 before any page is painted, while the same corpus run with `--write` exits 0 and rewrites the header — the repair the gate's own message points at is available.
