# Phase 1301 — HTTPS name constraints cover RFC822 and URI SANs

- **Finding:** [1301 — Name constraints skipped RFC822 and URI SANs](../findings/1301-name-constraints-skipped-rfc822-and-uri.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Harness:** `tools/security/verify_https.py`
- **Pull request:** `#1301`
- **Date:** 2026-12-11

## What changed

### 1. Six fixtures exercise RFC822 and URI name constraints

The HTTPS differential already covered DNS and `iPAddress` name constraints,
but had no `rfc822Name` or `uniformResourceIdentifier` SANs. Six fixtures now
exercise each form with a positive control, a name outside a permitted
subtree, and a name inside an excluded subtree:

| SAN form | intermediate constraint | leaf SAN value | Python `ssl` and Litebird |
| :--- | :--- | :--- | :--- |
| RFC822 | `permitted;email:.example.test` | `ops@api.example.test` | accepted control |
| RFC822 | `permitted;email:.example.test` | `ops@outside.test` | code 47, `permitted subtree violation` |
| RFC822 | `excluded;email:blocked.test` | `ops@blocked.test` | code 48, `excluded subtree violation` |
| URI | `permitted;URI:.example.test` | `https://api.example.test/resource` | accepted control |
| URI | `permitted;URI:.example.test` | `https://outside.test/resource` | code 47, `permitted subtree violation` |
| URI | `excluded;URI:blocked.test` | `https://blocked.test/resource` | code 48, `excluded subtree violation` |

The leading-dot permitted subtrees admit the `api.example.test` subdomain.
Each leaf also has a `DNS:localhost` SAN, and the clients connect to
`localhost`; this keeps TLS server-identity matching separate from the
RFC822 or URI constraint being tested. The URI SANs include a scheme and path,
so the constraint is exercised against a URI with the constrained host.

`confirm_verify_names` now builds outside-permitted and excluded probes for
both SAN forms and reads the resulting error names from `openssl verify`.
The main differential then checks the same certificate bytes with Python's
`ssl` and Litebird. The accepted controls must reach HTTP; the four refusals
must report the matching code and reach no HTTP request.

### 2. No engine change was needed

`src/net/ResourceLoader.cpp` is unchanged. Litebird already agrees with
Python's `ssl` for the new cases; this closes a coverage gap in the harness,
not an observed TLS-verification defect. Python's client and Litebird use the
same OpenSSL library, so this is not an independent TLS implementation test.

## How it is verified

- `make security-https` → **66 HTTPS cases; 0 failures** (60 before).
- The six new cases: both permitted controls are accepted; the outside
  RFC822 and URI names are refused with code 47; the excluded RFC822 and URI
  names are refused with code 48. Python `ssl` and Litebird agree, and every
  refusal occurs before HTTP.
- `python3 -m py_compile tools/security/verify_https.py` and `git diff --check`
  pass.

## What is still open

Name constraints on the subject DN and a critical `nameConstraints`
extension remain untested. The broader task still has online OCSP/CRL
retrieval, default-on revocation, pinning, TLS 1.3 resumption, and an
independent TLS implementation open.
