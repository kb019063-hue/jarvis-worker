# Finding 580: A zero Date timezone offset had the wrong sign

## What was wrong

`Date.prototype.getTimezoneOffset` computed the negative of the local
UTC offset. For a zero offset that produced `-0`, observable through
`Object.is` or a reciprocal. ECMA-262 instead specifies subtraction of
LocalTime(t) from t followed by division by milliseconds per minute;
identical finite timestamps subtract to `+0`.

This also broke the pinned offsetless-date parsing test in UTC because
the test derives its expected timestamp from the getter. The parser's
`+0` was correct; the getter made the expected value `-0`.

## What changed

Use `(t - to_local(t)) / 60000.0` after the existing brand/NaN checks.
Offset lookup and timezone algorithms, parser behavior and metadata are
unchanged. This is not a parser fix or a timezone database change.

## Verification

[Phase 580](../phases/580-date-timezone-zero.md) has executable commands
and pinned standard/test262 references. All **77 focused checks** pass
in Node v22.22.3, the fixed plain engine and the canonical ASan/UBSan
engine across UTC, London, New York and Kolkata. The saved base fails **41 in UTC and 16 in London**; it
already passes the nonzero-offset cases in New York and Kolkata.

Combined Date/Annex B Date test262 improves **622 → 623/634 in UTC**, one
gained and zero lost. Ordinary Date improves **598 → 599/610**, the parse
directory **7 → 8/8**, and Annex B Date stays **24/24**. This gain corrects
the expected-value getter in `parse/without-utc-offset.js`, not parsing.
Sanitizer and broader-gate evidence is recorded in the phase write-up.

## What is still open

Closed only for signed zero in timezone offsets. General timezone/DST
algorithms, historical sub-minute offsets, locales, realms and other Date
parsing/ISO validation and metadata remain separate. No full Date or
timezone conformance claim is made.
