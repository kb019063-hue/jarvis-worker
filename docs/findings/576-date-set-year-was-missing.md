# Finding 576: The legacy Date year setter was missing

## What was wrong

`Date.prototype.setYear` was absent although the engine exposes the Annex B
legacy Date API. It is not an alias for `setFullYear`: it applies the
1900-based two-digit-year mapping and has specified internal-slot,
snapshot, conversion, invalid-Date recovery and TimeClip behavior.

## What changed

Install a branded, non-constructible, length-one method with the normal
prototype data descriptor. Snapshot/localize DateValue before converting
the year, recover NaN at calendar +0, apply the MakeFullYear mapping, then
reuse the calendar/UTC/TimeClip helpers. A thrown conversion preserves
its side effects instead of overwriting the Date. Existing setters,
parsing and timezone algorithms are unchanged.

## Verification

[Phase 576](../phases/576-date-set-year.md) has executable reproduction
commands and pinned standard/test262 references. All **171 focused checks**
pass in the fixed plain engine and canonical ASan/UBSan engine in UTC,
New York and Kolkata; the saved base fails **160 per zone**. Combined Date/Annex B Date test262 improves
**608 → 622/634**, 14 gained and zero lost. All **14/14** setYear cases and
**24/24** Annex B Date cases now pass; ordinary Date stays **598/610**.

Node v22.22.3 matches **168/171** focused checks. Its three differences
use calendar fields changed during year conversion instead of the
specified snapshot; they are retained as standard-based assertions, not
rewritten to Node's answer. The phase explains the counterexample and
why the two existing test262 snapshot cases pass in Node nevertheless.
Sanitizer and broader-gate evidence is recorded in the phase write-up.

## What is still open

Closed for this missing legacy setter. Other ISO/legacy parsing,
timezone/DST algorithms, locales, realms and unrelated Date metadata
remain separate. This is not full Date or ECMAScript conformance.
