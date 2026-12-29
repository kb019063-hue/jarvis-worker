# Finding 1614 — The CRL's validity window was never exercised

- **Phase:** [1614 — A CRL's own dates are exercised: an expired CRL and one not yet valid](../phases/1614-a-crls-own-dates-are-exercised.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-29

## Root cause

The HTTPS harness held trust, path building, validity, identity, revocation,
purpose and name constraints to fixtures. It never held a CRL's **own**
validity window to one, because it could not build one: every CRL in the
repository's HTTPS fixtures was written with `openssl ca -gencrl -crldays 2`,
and `-crldays` can only say "this many days from now". A CRL that expired
yesterday, and a CRL that is not valid until tomorrow, were not fixtures that
could exist.

The task file recorded the gap and, with it, a belief: that `openssl ca
-gencrl` *cannot* put a `nextUpdate` in the past. That belief was true of the
options in use and false of the tool — OpenSSL 3.0's `ca` takes
`-crl_lastupdate` and `-crl_nextupdate`, and signs the dates into the CRL as
it writes it. A belief of that kind is worth more than a gap: it stops the
next reader from looking.

The engine's verify callback names the two codes in the family it waives at
the anchor's depth — "CRL not yet valid (11), CRL has expired (12)" — so the
engine knew the codes and nothing ever asked it for them.

This was a coverage gap, not an observed implementation defect. Litebird's
OpenSSL verification already refuses both fixtures the way OpenSSL does.

## The fix

`tools/security/verify_https.py` gains `dated_crl()`, which writes a CRL with
the `lastUpdate` and `nextUpdate` asked for, and two fixtures built with it:
one whose window closed two days ago, and one whose window opens in two days.
The control is the CRL the harness has always made, good for the next two
days, and it must still leave the chain acceptable — so that a refusal is
the dates' doing and not the CRL check refusing everything.

`confirm_verify_names` builds the same two fixtures and reads the codes back
over the name table the way it already does for the revocation, path-length,
purpose and name-constraint names, so the two words (`CRL has expired`,
`CRL is not yet valid`) come from `openssl verify` rather than from anyone's
memory of them.

The two differential cases are decided twice on the same bytes, by Python's
verifying `ssl` client and by Litebird's CLI; a refusal must carry the right
code and send no HTTP byte, and an acceptance must render the marker the
fixture served. `tests/suites/1614-https-crl-dates.cpp` holds the same two
answers in process, with the control beside them, and it was made to fail:
with the expected code changed from 12 to 13 it stops at the assertion.

No engine code changed. All three verdicts already agreed between the engine
and the oracle; the result is the missing regression coverage, not a claim of
an engine behaviour change.

## Bite proof

Before this phase, `make security-https` reported 71 cases, none of which had
a CRL outside its two-day window. It now reports **73 HTTPS cases; 0
failures**. The expired CRL is refused with code 12 `CRL has expired` and the
not-yet-valid CRL with code 11 `CRL is not yet valid`, in Python `ssl` and in
Litebird alike, with no HTTP request reaching the server for either; the
control still loads.

The suite is not vacuous: with the expected code changed from 12 to 13 it
fails at `tests/suites/1614-https-crl-dates.cpp:263`.

The suite is also clean under ASan and UBSan, and the sanitizer in that
binary is live — a deliberate heap-buffer-overflow in the suite is reported
rather than ignored.
