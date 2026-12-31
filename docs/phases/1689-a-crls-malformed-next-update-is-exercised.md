# Phase 1689 — A CRL's malformed `nextUpdate` is exercised

- **Finding:** [1689 — The CRL's third date had no fixture](../findings/1689-the-crls-third-date-had-no-fixture.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Harness:** `tools/security/verify_https.py`
- **Engine:** `src/net/ResourceLoader.cpp`
- **Suite:** `tests/suites/1689-https-crl-malformed-next-update.cpp`
- **Pull request:** `#1689`
- **Date:** 2026-12-29

## What was wrong

Phase 1614 exercised two of a CRL's three dates: `lastUpdate` with an expired
`nextUpdate` (code 12) and one in the future (code 11). The third date, a
malformed `nextUpdate` field, had no fixture. The task file said why:

> a CRL with a broken field cannot be signed with one.

That was true of `openssl ca -gencrl`, which validates `-crl_nextupdate`
before it signs, and false of the format. A CRL is a signed DER structure:
the `nextUpdate` UTCTime inside `tbsCertList` can be replaced with a
same-length invalid ASN.1 time — month `39`, say — and `tbsCertList` can
then be signed afresh with the issuer's own key. The signature verifies, the
structure parses, and the verifier reaches the bad time field instead of
failing at the signature (code 8).

Measuring the fixture also corrected the error number. The engine's
`crl_anchor_preverify` named "error in CRL next update field (13)"; on this
OpenSSL 3.0.20, `X509_V_ERR_ERROR_IN_CRL_NEXT_UPDATE_FIELD` is **16** and 13
is `X509_V_ERR_ERROR_IN_CERT_NOT_BEFORE_FIELD`. `openssl verify` and Python's
`ssl` both report code 16 with the wording "format error in CRL's nextUpdate
field" (a wording that differs from the older "error in CRL next update
field" the task file quoted).

## What changed

### 1. `tools/security/verify_https.py`

`malformed_next_update_crl()` builds a control CRL with `openssl ca -gencrl`,
converts it to DER, finds the second `UTCTime` among `tbsCertList`'s direct
fields, changes its two month digits to `39`, signs `tbsCertList` with
`openssl dgst -sha256 -sign <issuer key>`, and rebuilds the outer
`CertificateList` sequence with the original `signatureAlgorithm` and the new
signature. No new Python dependency is taken.

- `_VERIFY_NAMES` gains `16: "format error in CRL's nextUpdate field"` and
  `CODE_FOR_REASON` maps that wording back to 16, so the engine is held to
  the code the independent client reported.
- `confirm_verify_names()` builds the fixture under the names root and asks
  `openssl verify -crl_check` for code 16's wording live, the same way
  Phase 1614 earned 11 and 12.
- The CRL cases in the HTTPS run now include a signed CRL with a malformed
  `nextUpdate`, held to the wording from Python's `ssl` and to code 16 from
  the engine.

### 2. `src/net/ResourceLoader.cpp`

`crl_anchor_preverify()` adds `case 16` to the CRL-family switch and corrects
the comment: the next-update-field code is 13 in older OpenSSL and 16 in
OpenSSL 3.0. The anchor-depth waiver now recognises the OpenSSL 3.0 number
for the same fault.

### 3. `tests/suites/1689-https-crl-malformed-next-update.cpp`

A self-contained in-process suite on the Phase 1614 pattern: it creates a
temporary EC root and leaf, a control CRL and the patched-and-resigned
malformed CRL (DER walk and base64 encoding in C++, signing by `openssl dgst`),
and serves one loopback TLS request under each bundle. The control answers
200; the malformed CRL is refused with `certificate verification failed
(code 16` before any HTTP byte reaches the server.

## Measured

`make security-https` passes **74** cases with 0 failures (73 before), with
the new case reading:

> PASS a CRL with a malformed nextUpdate is refused: Python=format error in
> CRL's nextUpdate field, Litebird refused it: code 16 format error in CRL's
> nextUpdate field

`confirm_verify_names()` earned code 16's wording live from `openssl verify`
on the same fixture. `make suite
SUITE=tests/suites/1689-https-crl-malformed-next-update.cpp` passes 1/1: the
clean-CRL control loads, and the malformed CRL is refused with
`certificate verification failed (code 16` before any HTTP byte reaches the
loopback server. The two neighbouring CRL suites,
`1614-https-crl-dates.cpp` and `1096-https-full-chain-crl.cpp`, still pass.
`make test` in this sandbox failed twice in the unrelated worker-lifecycle
suite `worker_concurrent_startup_nested_and_clean_shutdown` (`wait_for(js,
"done === 8")`), which passes on its own (`make suite SUITE=...`) and in a
one-suite stretch; that suite stands earlier in the run than any file of
`tests/suites/` and never calls certificate verification, so the failure is
the sandbox's timing, not this change. CI on the head commit is the arbiter.
