# Finding 1689 — The CRL's third date had no fixture

- **Phase:** [1689 — A CRL's malformed `nextUpdate` is exercised](../phases/1689-a-crls-malformed-next-update-is-exercised.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Date:** 2026-12-29

## Root cause

Phase 1614 covered an expired CRL and a not-yet-valid CRL, and recorded the
remaining gap: a CRL whose `nextUpdate` field is malformed had no fixture,
"because a CRL with a broken field cannot be signed with one". That conclusion
came from the options of `openssl ca -gencrl`, which validates the dates
before signing, and was mistaken about the format: DER does not tie the
signature to the ASN.1 time's interpretation as a date. Replacing the month
digits of `nextUpdate` in `tbsCertList` with `39` and signing `tbsCertList`
again with the issuer's key produces a CRL whose signature verifies and whose
only fault is the field itself.

A second, smaller blind spot came out of building it: the engine's
`crl_anchor_preverify` comment gave "error in CRL next update field" the
number 13, from an older OpenSSL numbering, and did not list the OpenSSL 3.0
number 16 in its CRL-family switch. Both Python's `ssl` and `openssl verify`
report 16 ("format error in CRL's nextUpdate field") for this fixture.

## Resolution

The harness now builds the signed malformed fixture with no new dependency,
earns the code's wording from `openssl verify`, and holds Python's `ssl` and
Litebird to the same verdict and code. `crl_anchor_preverify` names and
handles 16. The task file's stale code 13 is corrected.

This was a coverage gap and an error-number mismatch, not an observed
implementation defect: Litebird's OpenSSL verification already refused the
fixture the way OpenSSL does. Online OCSP/CRL retrieval, default-on
revocation, pinning, TLS 1.3 resumption and an independent TLS implementation
remain open on the task row.
